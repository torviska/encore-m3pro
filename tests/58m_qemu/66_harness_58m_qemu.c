/*
 * 66_harness_58m_qemu.c
 *
 * Comprehensive off-device QEMU MIPS32r2/O32 test suite executing the REAL
 * extracted blob, trampoline, and all 5 hooks + continuations from
 * 66_player_58m_experimental.elf (Strategy D + remove fix + double-load fix).
 *
 * Tracks every allocation (malloc/realloc/free), DB refcount, stmt lifecycle,
 * and fallback invocations. Uses mocked SQLite/libc in QEMU (NOT song.db real).
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Real extracted entrypoints invoked via raw hook wrappers in .s */
extern int raw_db_load_data(void *wrapper, int arg1);
extern int raw_db_unload_data(void *wrapper, int arg1);
extern int raw_db_data_set_destroy(void *wrapper);
extern char *raw_db_song_item_get_title(void *row, int *need_free);
extern int raw_db_song_data_set_remove_tail(void *stmt, void *dataset);

/* Hardcoded DB manager pointer at VA 0x00af0f10 (mapped by linker script) */
extern void *g_db_manager_slot;

/* ---- Tracked allocator (zero-leak verification) ---- */
#define MAX_ALLOCS 128
typedef struct {
    void *ptr;
    size_t size;
    int active;
} AllocRec;

static AllocRec g_allocs[MAX_ALLOCS];
static unsigned char g_heap[4 * 1024 * 1024];
static size_t g_heap_pos = 0;

static int g_malloc_call_no = 0;
static int g_fail_malloc_at = -1;
static int g_fail_malloc_at2 = -1;
static int g_realloc_call_no = 0;
static int g_fail_realloc_at = -1;
static int g_realloc_grow_count = 0;
static int g_realloc_shrink_count = 0;
static int g_live_allocs = 0;
static int g_total_allocs = 0;

static void reset_allocator(void)
{
    memset(g_allocs, 0, sizeof(g_allocs));
    g_heap_pos = 0;
    g_malloc_call_no = 0;
    g_fail_malloc_at = -1;
    g_fail_malloc_at2 = -1;
    g_realloc_call_no = 0;
    g_fail_realloc_at = -1;
    g_realloc_grow_count = 0;
    g_realloc_shrink_count = 0;
    g_live_allocs = 0;
    g_total_allocs = 0;
}

static void *raw_bump_alloc(size_t sz)
{
    size_t aligned = (sz + 7u) & ~7u;
    if (aligned == 0) aligned = 8u;
    if (g_heap_pos + aligned > sizeof(g_heap)) return NULL;
    void *p = g_heap + g_heap_pos;
    g_heap_pos += aligned;
    for (int i = 0; i < MAX_ALLOCS; ++i) {
        if (!g_allocs[i].active) {
            g_allocs[i].ptr = p;
            g_allocs[i].size = sz;
            g_allocs[i].active = 1;
            g_live_allocs++;
            g_total_allocs++;
            return p;
        }
    }
    return NULL;
}

void *mock_malloc(unsigned int size)
{
    int n = ++g_malloc_call_no;
    if (n == g_fail_malloc_at || n == g_fail_malloc_at2)
        return NULL;
    return raw_bump_alloc(size);
}

void *mock_realloc(void *ptr, unsigned int size)
{
    int n = ++g_realloc_call_no;
    if (!ptr)
        return mock_malloc(size);
    int found = -1;
    for (int i = 0; i < MAX_ALLOCS; ++i) {
        if (g_allocs[i].active && g_allocs[i].ptr == ptr) {
            found = i;
            break;
        }
    }
    if (found < 0)
        return NULL;
    size_t old_sz = g_allocs[found].size;
    if (size > old_sz) g_realloc_grow_count++;
    else if (size < old_sz) g_realloc_shrink_count++;

    if (n == g_fail_realloc_at)
        return NULL; /* original ptr remains valid per realloc contract */

    void *np = raw_bump_alloc(size);
    if (!np) return NULL;
    size_t copy_sz = old_sz < size ? old_sz : size;
    memcpy(np, ptr, copy_sz);
    g_allocs[found].active = 0;
    g_live_allocs--;
    return np;
}

void mock_safe_release(void **p)
{
    if (!p || !*p) return;
    void *target = *p;
    for (int i = 0; i < MAX_ALLOCS; ++i) {
        if (g_allocs[i].active && g_allocs[i].ptr == target) {
            g_allocs[i].active = 0;
            g_live_allocs--;
            *p = NULL;
            return;
        }
    }
    /* Unknown pointer (e.g. static test struct) — do NOT decrement live count */
    fprintf(stderr, "FATAL: safe_release called on untracked ptr %p!\n", target);
    exit(99);
}

/* ---- Mock DB & SQLite ---- */
typedef struct {
    int id;
    const char *title;
    const char *name;
} MockRow;

static const MockRow g_default_rows[] = {
    { 109, "Song Nine",           "file09.flac" },      /* filtered out when not in ids */
    { 103, "Title 103",           "name103.flac" },
    { 106, NULL,                  "O'Connor — 東京 🎧" },
    { 112, "",                    "Fallback Empty 112" },
    { 115, NULL,                  NULL },               /* both NULL -> miss/fallback */
    { 118, "Long Classical Symphony No. 9 in D Minor Op. 125 — Allegro ma non troppo Live in Tokyo 2024 Remaster Special Edition Very Long String For Realloc Growth Test 01234567890123456789 [Extra padding to exceed 256 byte initial pool buffer and verify realloc growth path cleanly 0123456789ABCDEF]", "long118.flac" },
    { 121, "Track 121 Final",     "name121.flac" },
    { 124, "Unlisted 124",        "unlisted124.flac" },
};

static const MockRow *g_rows = g_default_rows;
static int g_num_rows = (int)(sizeof(g_default_rows) / sizeof(g_default_rows[0]));
static int g_row_cursor = -1;
static int g_step_fail_at = -1;
static int g_step_count = 0;
static int g_get_db_rc = 0;
static int g_db_refcount = 0;
static int g_prepare_rc = 0;
static int g_prepare_null_stmt = 0;
static int g_prepare_emit_stmt_on_fail = 0;
static int g_stmt_open = 0;
static int g_finalize_calls = 0;
static int g_fallback_calls = 0;
static int g_fake_db_handle = 0x12345678;
static void *g_fake_manager = &g_fake_db_handle;
static int g_fake_stmt_handle = 0x55aa55aa;

static void reset_db(void)
{
    g_rows = g_default_rows;
    g_num_rows = (int)(sizeof(g_default_rows) / sizeof(g_default_rows[0]));
    g_row_cursor = -1;
    g_step_fail_at = -1;
    g_step_count = 0;
    g_get_db_rc = 0;
    g_db_refcount = 0;
    g_prepare_rc = 0;
    g_prepare_null_stmt = 0;
    g_prepare_emit_stmt_on_fail = 0;
    g_stmt_open = 0;
    g_finalize_calls = 0;
    g_fallback_calls = 0;
    g_fake_db_handle = 0x12345678;
    g_fake_manager = &g_fake_db_handle;
    g_db_manager_slot = &g_fake_manager;
}

int mock_get_db(void)
{
    if (g_get_db_rc != 0) return g_get_db_rc;
    g_db_refcount++;
    return 0;
}

int mock_release_db(void)
{
    g_db_refcount--;
    return 0;
}

int mock_sqlite3_prepare_v2(void *db, const char *sql, int nbytes, void **stmt, const char **tail)
{
    (void)db; (void)nbytes; (void)tail;
    if (!sql || strcmp(sql, "SELECT ID, TITLE, NAME FROM SONG") != 0) {
        fprintf(stderr, "FATAL: unexpected SQL: %s\n", sql ? sql : "NULL");
        exit(98);
    }
    if (g_prepare_rc != 0) {
        if (g_prepare_emit_stmt_on_fail) {
            *stmt = &g_fake_stmt_handle;
            g_stmt_open++;
        } else {
            *stmt = NULL;
        }
        return g_prepare_rc;
    }
    if (g_prepare_null_stmt) {
        *stmt = NULL;
        return 0;
    }
    *stmt = &g_fake_stmt_handle;
    g_stmt_open++;
    g_row_cursor = -1;
    return 0;
}

int mock_sqlite3_step(void *stmt)
{
    (void)stmt;
    g_step_count++;
    if (g_step_count == g_step_fail_at)
        return 1; /* SQLITE_ERROR */
    g_row_cursor++;
    if (g_row_cursor < g_num_rows)
        return 100; /* SQLITE_ROW */
    return 101; /* SQLITE_DONE */
}

int mock_sqlite3_column_int(void *stmt, int col)
{
    (void)stmt;
    if (col != 0 || g_row_cursor < 0 || g_row_cursor >= g_num_rows) return -1;
    return g_rows[g_row_cursor].id;
}

const unsigned char *mock_sqlite3_column_text(void *stmt, int col)
{
    (void)stmt;
    if (g_row_cursor < 0 || g_row_cursor >= g_num_rows) return NULL;
    if (col == 1) return (const unsigned char *)g_rows[g_row_cursor].title;
    if (col == 2) return (const unsigned char *)g_rows[g_row_cursor].name;
    return NULL;
}

int mock_sqlite3_finalize(void *stmt)
{
    (void)stmt;
    g_finalize_calls++;
    if (g_stmt_open > 0) g_stmt_open--;
    return 0;
}

int mock_query_song_name_by_id(char **dst, int song_id)
{
    g_fallback_calls++;
    char buf[64];
    snprintf(buf, sizeof(buf), "FALLBACK-%d", song_id);
    char *s = (char *)mock_malloc((unsigned int)(strlen(buf) + 1));
    if (!s) {
        mock_safe_release((void **)dst);
        return -1;
    }
    memcpy(s, buf, strlen(buf) + 1);
    mock_safe_release((void **)dst);
    *dst = s;
    return 0;
}

/* ---- Simulated dataset/wrapper/row matching exact FW 1.1.1 offsets ---- */
typedef struct {
    int song_id;
    int pad;
    void *dataset;
} SimItem;

typedef struct {
    int f0;
    int f4;
    SimItem *item;
} SimRow;

#define DATASET_SIZE 0xcc
#define WRAPPER_SIZE 0x48

static unsigned char *alloc_dataset_and_wrapper(unsigned char **out_wrapper,
                                                const int *ids, int count,
                                                SimItem *items, SimRow *rows)
{
    unsigned char *ds = (unsigned char *)mock_malloc(DATASET_SIZE);
    unsigned char *wr = (unsigned char *)mock_malloc(WRAPPER_SIZE);
    if (!ds || !wr) exit(97);
    memset(ds, 0, DATASET_SIZE);
    memset(wr, 0, WRAPPER_SIZE);

    if (count > 0) {
        int *id_buf = (int *)mock_malloc((unsigned int)count * 4u);
        memcpy(id_buf, ids, (size_t)count * 4u);
        *(int **)(ds + 0x00) = id_buf;
        *(int *)(ds + 0x20) = count;
        for (int i = 0; i < count; ++i) {
            items[i].song_id = ids[i];
            items[i].pad = 0;
            items[i].dataset = ds;
            rows[i].f0 = 0;
            rows[i].f4 = 0;
            rows[i].item = &items[i];
        }
        *(void **)(ds + 0x34) = rows;
    }
    *(void **)(wr + 0x44) = ds;
    *out_wrapper = wr;
    return ds;
}

static void free_dataset_rows_field_sim(unsigned char *ds)
{
    /* Simulates rest of original db_unload_data clearing +0x34 / +0x00 / +0x20 */
    *(void **)(ds + 0x34) = NULL;
    *(void **)(ds + 0x00) = NULL;
    *(int *)(ds + 0x20) = 0;
}

static void check(int cond, const char *msg, int case_id)
{
    if (!cond) {
        fprintf(stderr, "FAIL [case %d]: %s\n", case_id, msg);
        exit(1);
    }
}

static void check_clean(int case_id)
{
    check(g_db_refcount == 0, "db_refcount leaked", case_id);
    check(g_stmt_open == 0, "sqlite3_stmt leaked", case_id);
    check(g_live_allocs == 0, "heap allocations leaked", case_id);
}

static void expect_title(SimRow *row, const char *expected, int expect_fb_delta, int case_id)
{
    int before_fb = g_fallback_calls;
    int need_free = 0;
    char *t = raw_db_song_item_get_title(row, &need_free);
    check(need_free == 1, "need_free != 1", case_id);
    check(t != NULL, "returned NULL title unexpectedly", case_id);
    check(strcmp(t, expected) == 0, "title mismatch", case_id);
    check(g_fallback_calls - before_fb == expect_fb_delta, "fallback delta mismatch", case_id);

    /* Ownership test: mutating returned string must not affect cache */
    char saved = t[0];
    t[0] = (saved == 'Z') ? 'Y' : 'Z';
    mock_safe_release((void **)&t);
    int need_free2 = 0;
    char *t2 = raw_db_song_item_get_title(row, &need_free2);
    check(t2 != NULL && strcmp(t2, expected) == 0, "ownership mutation corrupted cache", case_id);
    mock_safe_release((void **)&t2);
}

/* ---- Individual test cases ---- */
static void run_case_0_full_lifecycle(void)
{
    reset_allocator(); reset_db();
    /* Out-of-order filtered IDs (excludes 109 and 124; includes missing 999) */
    const int ids[] = { 121, 106, 999, 112, 103, 115 };
    const int n = 6;
    SimItem items[6]; SimRow rows[6];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, n, items, rows);

    check(raw_db_load_data(wr, 0) == 0, "load returned nonzero", 0);
    check(g_db_refcount == 0 && g_stmt_open == 0, "DB/stmt held after load", 0);
    check(*(void **)(ds + 0xbc) != NULL, "pool NULL", 0);
    check(*(void **)(ds + 0xc0) != NULL, "offsets NULL", 0);
    check(*(uint32_t *)(ds + 0xc4) == (uint32_t)n, "cached_count wrong", 0);

    expect_title(&rows[0], "Track 121 Final", 0, 0);
    expect_title(&rows[1], "O'Connor — 東京 🎧", 0, 0);
    expect_title(&rows[2], "FALLBACK-999", 1, 0);
    expect_title(&rows[3], "Fallback Empty 112", 0, 0);
    expect_title(&rows[4], "Title 103", 0, 0);
    expect_title(&rows[5], "FALLBACK-115", 1, 0);       /* both NULL -> fallback */

    raw_db_unload_data(wr, 0);
    check(*(void **)(ds + 0xbc) == NULL && *(void **)(ds + 0xc0) == NULL, "cache not cleared on unload", 0);
    check(*(uint32_t *)(ds + 0xc4) == 0, "cached_count not cleared on unload", 0);
    free_dataset_rows_field_sim(ds);
    raw_db_data_set_destroy(wr);
    check_clean(0);
    printf("Case  0 (full lifecycle + filtered/unordered/Unicode/ownership): 58M-OK\n");
}

static void run_case_1_realloc_grow_and_shrink(void)
{
    reset_allocator(); reset_db();
    /* Force initial 256B pool to grow when storing long title (118) + others */
    const int ids[] = { 103, 118, 121, 106 };
    SimItem items[4]; SimRow rows[4];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 4, items, rows);
    (void)ds;

    check(raw_db_load_data(wr, 0) == 0, "load failed", 1);
    check(g_realloc_grow_count >= 1, "expected pool realloc grow", 1);
    check(g_realloc_shrink_count >= 1, "expected pool realloc shrink-to-fit", 1);
    expect_title(&rows[1], g_default_rows[5].title, 0, 1);
    expect_title(&rows[3], "O'Connor — 東京 🎧", 0, 1);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(1);
    printf("Case  1 (pool realloc grow + shrink-to-fit): 58M-OK\n");
}

static void run_case_2_shrink_fail_keeps_pool(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103, 106, 112, 121 };
    SimItem items[4]; SimRow rows[4];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 4, items, rows);
    g_fail_realloc_at = 1; /* shrink-to-fit realloc fails -> must keep valid pool! */

    check(raw_db_load_data(wr, 0) == 0, "load failed", 2);
    check(*(void **)(ds + 0xbc) != NULL, "pool lost on shrink fail", 2);
    expect_title(&rows[0], "Title 103", 0, 2);
    expect_title(&rows[1], "O'Connor — 東京 🎧", 0, 2);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(2);
    printf("Case  2 (shrink-to-fit realloc fail keeps valid pool): 58M-OK\n");
}

static void run_case_3_grow_realloc_fail(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103, 118, 121 };
    SimItem items[3]; SimRow rows[3];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 3, items, rows);
    g_fail_realloc_at = 1; /* growth realloc fails */

    check(raw_db_load_data(wr, 0) == 0, "load should still return 0", 3);
    check(*(void **)(ds + 0xbc) == NULL && *(void **)(ds + 0xc0) == NULL, "cache not freed on grow fail", 3);
    expect_title(&rows[0], "FALLBACK-103", 1, 3);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(3);
    printf("Case  3 (growth realloc fail cleans up cleanly): 58M-OK\n");
}

static void run_case_4_remove_invalidates(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103, 106, 112, 121 };
    SimItem items[4]; SimRow rows[4];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 4, items, rows);

    raw_db_load_data(wr, 0);
    expect_title(&rows[1], "O'Connor — 東京 🎧", 0, 4);

    /* Simulate db_song_data_set_remove shifting ids/records and decrementing count */
    int *id_buf = *(int **)(ds + 0x00);
    id_buf[1] = id_buf[2];
    id_buf[2] = id_buf[3];
    items[1].song_id = items[2].song_id;
    items[2].song_id = items[3].song_id;
    *(int *)(ds + 0x20) = 3;

    g_stmt_open = 1;
    int before_fin = g_finalize_calls;
    int rc = raw_db_song_data_set_remove_tail(&g_fake_stmt_handle, ds);
    check(rc == 0, "remove hook returned nonzero", 4);
    check(g_stmt_open == 0 && (g_finalize_calls - before_fin) == 1, "sqlite3_finalize not called", 4);
    check(*(void **)(ds + 0xbc) == NULL && *(void **)(ds + 0xc0) == NULL, "cache NOT invalidated on remove!", 4);
    check(*(uint32_t *)(ds + 0xc4) == 0, "cached_count NOT cleared on remove!", 4);

    /* Must NOT show stale shifted title "O'Connor" for ID 112! */
    expect_title(&rows[1], "FALLBACK-112", 1, 4);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(4);
    printf("Case  4 (REAL remove hook invalidates cache, no stale title/leak): 58M-OK\n");
}

static void run_case_5_remove_zero_deleted_keeps_cache(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103, 106, 112 };
    SimItem items[3]; SimRow rows[3];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 3, items, rows);

    raw_db_load_data(wr, 0);
    /* Remove opened, 0 deleted -> count unchanged */
    g_stmt_open = 1;
    raw_db_song_data_set_remove_tail(&g_fake_stmt_handle, ds);
    check(*(void **)(ds + 0xbc) != NULL, "cache wrongly dropped when 0 deleted", 5);
    expect_title(&rows[1], "O'Connor — 東京 🎧", 0, 5); /* still a cache hit! */

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(5);
    printf("Case  5 (REAL remove hook keeps cache when 0 deleted): 58M-OK\n");
}

static void run_case_6_double_load_no_leak(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103, 106, 112 };
    SimItem items[3]; SimRow rows[3];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 3, items, rows);
    (void)ds;

    raw_db_load_data(wr, 0);
    int live_after_first = g_live_allocs;
    raw_db_load_data(wr, 0); /* second load WITHOUT unload! */
    check(g_live_allocs == live_after_first, "double-load leaked previous cache!", 6);
    expect_title(&rows[0], "Title 103", 0, 6);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(6);
    printf("Case  6 (double-load without unload frees old cache): 58M-OK\n");
}

static void run_simple_fail_case(int case_id, const char *label,
                                 int fail_m1, int fail_m2,
                                 int get_db_rc, int null_mgr, int null_db,
                                 int prep_rc, int prep_null_stmt, int prep_emit_stmt,
                                 int step_fail_at, int empty_ids)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103, 106, 112 };
    SimItem items[3]; SimRow rows[3];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, empty_ids ? 0 : 3, items, rows);

    /* alloc_dataset_and_wrapper used 2 (or 3) malloc calls before load */
    if (fail_m1 > 0) g_fail_malloc_at = g_malloc_call_no + fail_m1;
    if (fail_m2 > 0) g_fail_malloc_at2 = g_malloc_call_no + fail_m2;
    g_get_db_rc = get_db_rc;
    if (null_mgr) g_db_manager_slot = NULL;
    if (null_db) g_fake_manager = NULL;
    g_prepare_rc = prep_rc;
    g_prepare_null_stmt = prep_null_stmt;
    g_prepare_emit_stmt_on_fail = prep_emit_stmt;
    g_step_fail_at = step_fail_at;

    check(raw_db_load_data(wr, 0) == 0, "load returned nonzero", case_id);
    check(*(void **)(ds + 0xbc) == NULL && *(void **)(ds + 0xc0) == NULL, "cache left set on fail", case_id);
    check(g_db_refcount == 0 && g_stmt_open == 0, "DB/stmt leaked on fail", case_id);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(case_id);
    printf("Case %2d (%s): 58M-OK\n", case_id, label);
}

static void run_case_17_widget_copy_oom(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103, 106 };
    SimItem items[2]; SimRow rows[2];
    unsigned char *wr = NULL;
    (void)alloc_dataset_and_wrapper(&wr, ids, 2, items, rows);

    raw_db_load_data(wr, 0);
    g_fail_malloc_at = g_malloc_call_no + 1; /* widget copy fails */
    int need_free = 0;
    int before_fb = g_fallback_calls;
    char *t = raw_db_song_item_get_title(&rows[0], &need_free);
    check(t == NULL && need_free == 1 && g_fallback_calls == before_fb, "OOM contract violated", 17);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(17);
    printf("Case 17 (widget copy OOM returns NULL, no fallback): 58M-OK\n");
}

static void run_case_18_no_matching_rows_pool_empty(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 888, 999 };
    SimItem items[2]; SimRow rows[2];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 2, items, rows);

    raw_db_load_data(wr, 0);
    check(*(void **)(ds + 0xbc) == NULL && *(void **)(ds + 0xc0) == NULL, "empty pool not released", 18);
    expect_title(&rows[0], "FALLBACK-888", 1, 18);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(18);
    printf("Case 18 (zero matching rows frees pool & offsets): 58M-OK\n");
}

static void run_case_19_repeated_destroy_and_bounds(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 103 };
    SimItem items[1]; SimRow rows[1];
    unsigned char *wr = NULL;
    unsigned char *ds = alloc_dataset_and_wrapper(&wr, ids, 1, items, rows);

    raw_db_load_data(wr, 0);
    /* Misaligned / out-of-bounds row must fall back cleanly */
    SimRow bad_row = { 0, 0, &items[0] };
    expect_title(&bad_row, "FALLBACK-103", 1, 19);

    raw_db_unload_data(wr, 0);
    (void)ds;
    raw_db_data_set_destroy(wr);
    check_clean(19);
    printf("Case 19 (misaligned/OOB row falls back cleanly): 58M-OK\n");
}

static void run_case_20_duplicate_ids_in_dataset(void)
{
    reset_allocator(); reset_db();
    const int ids[] = { 106, 103, 106 };
    SimItem items[3]; SimRow rows[3];
    unsigned char *wr = NULL;
    (void)alloc_dataset_and_wrapper(&wr, ids, 3, items, rows);

    raw_db_load_data(wr, 0);
    expect_title(&rows[0], "O'Connor — 東京 🎧", 0, 20);
    expect_title(&rows[1], "Title 103", 0, 20);
    expect_title(&rows[2], "O'Connor — 東京 🎧", 0, 20);

    raw_db_unload_data(wr, 0);
    raw_db_data_set_destroy(wr);
    check_clean(20);
    printf("Case 20 (duplicate IDs in dataset all populated): 58M-OK\n");
}

int main(void)
{
    printf("=== RODADA 66 — SUITE QEMU ESTENDIDA DO CANDIDATO 58M ===\n");
    run_case_0_full_lifecycle();
    run_case_1_realloc_grow_and_shrink();
    run_case_2_shrink_fail_keeps_pool();
    run_case_3_grow_realloc_fail();
    run_case_4_remove_invalidates();
    run_case_5_remove_zero_deleted_keeps_cache();
    run_case_6_double_load_no_leak();
    run_simple_fail_case(7,  "malloc fails on offsets",              1, 0, 0, 0, 0, 0, 0, 0, -1, 0);
    run_simple_fail_case(8,  "malloc fails on map",                  2, 0, 0, 0, 0, 0, 0, 0, -1, 0);
    run_simple_fail_case(9,  "malloc fails on initial+retry pool",   3, 4, 0, 0, 0, 0, 0, 0, -1, 0);
    run_simple_fail_case(10, "get_db fails",                         0, 0, -1,0, 0, 0, 0, 0, -1, 0);
    run_simple_fail_case(11, "db manager == NULL",                   0, 0, 0, 1, 0, 0, 0, 0, -1, 0);
    run_simple_fail_case(12, "db handle == NULL",                    0, 0, 0, 0, 1, 0, 0, 0, -1, 0);
    run_simple_fail_case(13, "prepare_v2 fails with stmt",           0, 0, 0, 0, 0, 1, 0, 1, -1, 0);
    run_simple_fail_case(14, "prepare_v2 ok with NULL stmt",         0, 0, 0, 0, 0, 0, 1, 0, -1, 0);
    run_simple_fail_case(15, "sqlite3_step error mid-scan",          0, 0, 0, 0, 0, 0, 0, 0,  3, 0);
    run_simple_fail_case(16, "count == 0 (empty dataset)",           0, 0, 0, 0, 0, 0, 0, 0, -1, 1);
    run_case_17_widget_copy_oom();
    run_case_18_no_matching_rows_pool_empty();
    run_case_19_repeated_destroy_and_bounds();
    run_case_20_duplicate_ids_in_dataset();
    printf("\n58M-FULL-QEMU-ALL-OK (21/21 scenarios passed, 0 leaks)\n");
    return 0;
}
