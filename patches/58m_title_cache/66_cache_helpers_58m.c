/*
 * FiiO M3 Pro FW 1.1.1 - Candidate 58M title-cache helpers (Strategy D).
 *
 * Key upgrades over 58j/58l:
 *  1) Single sequential scan: "SELECT ID, TITLE, NAME FROM SONG"
 *     matched against filtered dataset->ids via inline heapsort + binary search.
 *     Eliminates 20,000 individual B-tree seeks at list open.
 *  2) Single contiguous UTF-8 string pool + uint32_t offset array (+ shrink-to-fit)
 *     instead of 20,000 individual malloc() chunks (~225 KB less RAM, 2 allocs
 *     instead of 20,001, O(1) unload).
 *  3) Uses 12 confirmed-free contiguous bytes inside db_song_data_set (0xCC):
 *       +0xbc: char *pool
 *       +0xc0: u32  *offsets  (0xffffffffu = miss / fallback)
 *       +0xc4: u32   cached_count
 *  4) Fixes critical 58l bug in db_song_data_set_remove (0x005c02f4 hook):
 *     invalidates cache cleanly if dataset->count != cached_count.
 *  5) Fixes double-load leak: releases any existing cache at start of build().
 *
 * Compiled freestanding MIPS32r2/O32, non-PIC, no GOT/data/bss.
 */

typedef unsigned int u32;
typedef unsigned char u8;
typedef void *SqliteStmt;

extern void *malloc(u32 size);
extern void *realloc(void *ptr, u32 size);
extern int get_db(void);
extern int release_db(void);
extern int sqlite3_prepare_v2(void *db, const char *sql, int nbytes,
                              SqliteStmt *stmt, const char **tail);
extern int sqlite3_step(SqliteStmt stmt);
extern int sqlite3_column_int(SqliteStmt stmt, int column);
extern const u8 *sqlite3_column_text(SqliteStmt stmt, int column);
extern int sqlite3_finalize(SqliteStmt stmt);
extern void safe_release(void **p);
extern int query_song_name_by_id(char **dst, int song_id);

#define OFF_IDS          0x00u
#define OFF_COUNT        0x20u
#define OFF_RECORDS      0x34u
#define OFF_CACHE_POOL   0xbcu
#define OFF_CACHE_OFFS   0xc0u
#define OFF_CACHE_COUNT  0xc4u
#define NO_OFFSET        0xffffffffu
#define DB_MANAGER_PTR   0x00af0f10u

typedef struct {
    int id;
    int idx;
} IdIdx;

static const char scan_sql[] =
    "SELECT ID, TITLE, NAME FROM SONG";

static int replace_owned_string(char **dst, const char *src)
{
    u32 n = 0;
    char *fresh;
    u32 i;

    if (!dst)
        return -1;
    if (!src || !src[0]) {
        if (*dst)
            (*dst)[0] = 0;
        return 0;
    }

    while (src[n] != 0) {
        if (n == 0xfffffffeu) {
            safe_release((void **)dst);
            return -1;
        }
        ++n;
    }

    fresh = (char *)malloc(n + 1u);
    if (!fresh) {
        safe_release((void **)dst);
        return -1;
    }

    for (i = 0; i <= n; ++i)
        fresh[i] = src[i];

    safe_release((void **)dst);
    *dst = fresh;
    return 0;
}

static void release_dataset_cache(void *dataset)
{
    if (!dataset)
        return;
    safe_release((void **)((u8 *)dataset + OFF_CACHE_POOL));
    safe_release((void **)((u8 *)dataset + OFF_CACHE_OFFS));
    *(u32 *)((u8 *)dataset + OFF_CACHE_COUNT) = 0u;
}

static void sift_down(IdIdx *a, u32 start, u32 end)
{
    u32 root = start;
    while (root * 2u + 1u < end) {
        u32 child = root * 2u + 1u;
        if (child + 1u < end && a[child].id < a[child + 1u].id)
            ++child;
        if (a[root].id >= a[child].id)
            break;
        IdIdx tmp = a[root];
        a[root] = a[child];
        a[child] = tmp;
        root = child;
    }
}

static void heapsort_id_idx(IdIdx *a, u32 n)
{
    u32 i;
    for (i = n / 2u; i > 0u; --i)
        sift_down(a, i - 1u, n);
    for (i = n; i > 1u; --i) {
        IdIdx tmp = a[0];
        a[0] = a[i - 1u];
        a[i - 1u] = tmp;
        sift_down(a, 0u, i - 1u);
    }
}

static int find_id_first(const IdIdx *a, u32 n, int target)
{
    u32 lo = 0u;
    u32 hi = n;
    while (lo < hi) {
        u32 mid = lo + ((hi - lo) >> 1);
        if (a[mid].id < target)
            lo = mid + 1u;
        else
            hi = mid;
    }
    if (lo < n && a[lo].id == target)
        return (int)lo;
    return -1;
}

/* Entry point 1: end of db_load_data(dataset). */
int fiocache_build(void *dataset)
{
    int count_s, rc, db_acquired = 0;
    u32 count, i, pool_len = 0u, pool_cap = 0u;
    int *ids;
    u32 *offsets = (u32 *)0;
    IdIdx *map = (IdIdx *)0;
    char *pool = (char *)0;
    void *manager, *db;
    SqliteStmt stmt = (SqliteStmt)0;

    if (!dataset)
        return 0;

    /* Prevent leak if db_load_data is ever invoked twice without unload. */
    release_dataset_cache(dataset);

    count_s = *(int *)((u8 *)dataset + OFF_COUNT);
    ids = *(int **)((u8 *)dataset + OFF_IDS);
    if (count_s <= 0 || !ids || (u32)count_s > 0x1fffffffu)
        return 0;
    count = (u32)count_s;

    offsets = (u32 *)malloc(count * 4u);
    if (!offsets)
        return 0;
    for (i = 0u; i < count; ++i)
        offsets[i] = NO_OFFSET;

    map = (IdIdx *)malloc(count * 8u);
    if (!map)
        goto fail;
    for (i = 0u; i < count; ++i) {
        map[i].id = ids[i];
        map[i].idx = (int)i;
    }
    heapsort_id_idx(map, count);

    /* Initial pool sizing: gentle cap for 64 MB device, grows via realloc. */
    pool_cap = count * 32u;
    if (pool_cap < 256u)
        pool_cap = 256u;
    else if (pool_cap > 524288u)
        pool_cap = 524288u;
    pool = (char *)malloc(pool_cap);
    if (!pool) {
        pool_cap = 256u;
        pool = (char *)malloc(pool_cap);
        if (!pool)
            goto fail;
    }

    if (get_db() != 0)
        goto fail;
    db_acquired = 1;

    manager = *(void * volatile *)DB_MANAGER_PTR;
    if (!manager)
        goto fail;
    db = *(void **)manager;
    if (!db)
        goto fail;

    rc = sqlite3_prepare_v2(db, scan_sql, -1, &stmt, (const char **)0);
    if (rc != 0 || !stmt)
        goto fail;

    while ((rc = sqlite3_step(stmt)) == 100) {
        int id = sqlite3_column_int(stmt, 0);
        int pos = find_id_first(map, count, id);
        const u8 *title;
        u32 n = 0u, need, new_cap, off;

        if (pos < 0)
            continue;

        title = sqlite3_column_text(stmt, 1);
        if (!title || !title[0])
            title = sqlite3_column_text(stmt, 2);
        if (!title || !title[0])
            continue;

        while (title[n] != 0) {
            if (n >= 0x7ffffffeu)
                goto fail;
            ++n;
        }
        need = n + 1u;
        if (pool_len > 0x7ffffffeu - need)
            goto fail;

        if (pool_len + need > pool_cap) {
            new_cap = pool_cap;
            while (new_cap < pool_len + need) {
                if (new_cap > 0x3fffffffu)
                    goto fail;
                new_cap <<= 1;
            }
            char *np = (char *)realloc(pool, new_cap);
            if (!np)
                goto fail;
            pool = np;
            pool_cap = new_cap;
        }

        off = pool_len;
        for (i = 0u; i <= n; ++i)
            pool[off + i] = (char)title[i];
        pool_len += need;

        while ((u32)pos < count && map[pos].id == id) {
            offsets[map[pos].idx] = off;
            ++pos;
        }
    }

    if (rc != 101)
        goto fail;

    (void)sqlite3_finalize(stmt);
    stmt = (SqliteStmt)0;
    (void)release_db();
    db_acquired = 0;
    safe_release((void **)&map);

    if (pool_len == 0u) {
        safe_release((void **)&pool);
        safe_release((void **)&offsets);
        return 0;
    }

    /* Shrink-to-fit; failure safely keeps the existing valid pool. */
    if (pool_len < pool_cap) {
        char *shrunk = (char *)realloc(pool, pool_len);
        if (shrunk)
            pool = shrunk;
    }

    *(char **)((u8 *)dataset + OFF_CACHE_POOL) = pool;
    *(u32 **)((u8 *)dataset + OFF_CACHE_OFFS) = offsets;
    *(u32 *)((u8 *)dataset + OFF_CACHE_COUNT) = count;
    return 0;

fail:
    if (stmt)
        (void)sqlite3_finalize(stmt);
    if (db_acquired)
        (void)release_db();
    safe_release((void **)&map);
    safe_release((void **)&pool);
    safe_release((void **)&offsets);
    return 0;
}

/* Entry point 2: replaces query_song_name_by_id call in db_song_item_get_title. */
int fiocache_get_title(char **out, int song_id, void *row)
{
    void *item, *dataset;
    char *pool;
    u32 *offsets;
    void *records;
    int count;
    u32 base, current, delta, index, off;

    if (!out)
        return 0;

    item = row ? *(void **)((u8 *)row + 8) : (void *)0;
    dataset = item ? *(void **)((u8 *)item + 8) : (void *)0;
    if (dataset) {
        pool = *(char **)((u8 *)dataset + OFF_CACHE_POOL);
        offsets = *(u32 **)((u8 *)dataset + OFF_CACHE_OFFS);
        records = *(void **)((u8 *)dataset + OFF_RECORDS);
        count = *(int *)((u8 *)dataset + OFF_COUNT);
        if (pool && offsets && records && count > 0) {
            base = (u32)records;
            current = (u32)row;
            if (current >= base) {
                delta = current - base;
                if ((delta % 12u) == 0u) {
                    index = delta / 12u;
                    if (index < (u32)count) {
                        off = offsets[index];
                        if (off != NO_OFFSET) {
                            (void)replace_owned_string(out, pool + off);
                            return 0;
                        }
                    }
                }
            }
        }
    }
    return query_song_name_by_id(out, song_id);
}

/* Entry point 3: db_unload_data (0x005bdc84). */
void fiocache_release_ids_and_cache(void *dataset)
{
    if (!dataset)
        return;
    safe_release((void **)dataset);
    release_dataset_cache(dataset);
}

/* Entry point 4: db_data_set_destroy (0x005bddf0). */
void fiocache_destroy_dataset(void **dataset_field)
{
    void *dataset;
    if (!dataset_field)
        return;
    dataset = *dataset_field;
    if (dataset)
        release_dataset_cache(dataset);
    safe_release(dataset_field);
}

/* Entry point 5: db_song_data_set_remove (0x005c02f4). */
int fiocache_finalize_and_invalidate(SqliteStmt stmt, void *dataset)
{
    if (dataset) {
        u32 cached = *(u32 *)((u8 *)dataset + OFF_CACHE_COUNT);
        u32 current = *(u32 *)((u8 *)dataset + OFF_COUNT);
        if (cached != current)
            release_dataset_cache(dataset);
    }
    return sqlite3_finalize(stmt);
}
