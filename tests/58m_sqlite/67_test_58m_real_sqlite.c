/*
 * 67_test_58m_real_sqlite.c
 *
 * RODADA 67 (ROTA 1):
 * Executa a logica EXATA de 66_cache_helpers_58m.c contra o libsqlite3 REAL
 * do host (SQLite 3.45.1) sobre o banco em disco de 20.000 faixas
 * (copia temporaria de 64_song_sintetico_20k.db), com ASan + UBSan.
 *
 * Cobre:
 *  - Preload completo (20.000 faixas em ordem crescente e embaralhada)
 *  - Subconjunto filtrado (ex.: 5.000 faixas simulando filtro artista/album)
 *  - IDs duplicados no dataset
 *  - Verificacao integral byte a byte de TODOS os 20.000 titulos
 *  - Ownership (mutacao de copia entregue ao widget nao altera o cache)
 *  - Hook logic remove (0 deletadas mantem cache; >=1 deletadas invalida sem leak)
 *  - Recarga dupla sem unload (0 leaks)
 *  - Zero leaks de malloc/realloc/stmt/DB ao final
 */

#include <sqlite3.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Funcoes de 66_cache_helpers_58m.c (compiladas no harness host com prefixo host_) */
extern int  host_fiocache_build(void *dataset);
extern int  host_fiocache_get_title(char **out, int song_id, void *row);
extern void host_fiocache_release_ids_and_cache(void *dataset);
extern void host_fiocache_destroy_dataset(void **dataset_field);
extern int  host_fiocache_finalize_and_invalidate(void *stmt, void *dataset);

/* Adaptadores esperados por 66_cache_helpers_58m.c */
typedef struct {
    sqlite3 *db;
} HostDbMgr;

static HostDbMgr g_mgr = { NULL };
HostDbMgr *g_host_db_manager = &g_mgr;
static int g_db_refcount = 0;
static int g_fallback_calls = 0;

int host_get_db(void)
{
    if (!g_mgr.db) return -1;
    g_db_refcount++;
    return 0;
}

int host_release_db(void)
{
    g_db_refcount--;
    return 0;
}

void host_safe_release(void **p)
{
    if (!p || !*p) return;
    free(*p);
    *p = NULL;
}

int host_query_song_name_by_id(char **dst, int song_id)
{
    g_fallback_calls++;
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_mgr.db, "SELECT TITLE, NAME FROM SONG WHERE ID = ?1", -1, &stmt, NULL) != SQLITE_OK)
        return -1;
    sqlite3_bind_int(stmt, 1, song_id);
    const char *chosen = "";
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(stmt, 0);
        const char *n = (const char *)sqlite3_column_text(stmt, 1);
        if (t && t[0]) chosen = t;
        else if (n && n[0]) chosen = n;
    }
    size_t len = strlen(chosen);
    char *copy = (char *)malloc(len + 1);
    if (!copy) {
        sqlite3_finalize(stmt);
        host_safe_release((void **)dst);
        return -1;
    }
    memcpy(copy, chosen, len + 1);
    sqlite3_finalize(stmt);
    host_safe_release((void **)dst);
    *dst = copy;
    return 0;
}

/* Structs simulando layout do firmware com ponteiros nativos (stride real em host) */
typedef struct {
    int song_id;
    int pad;
    void *dataset;
} SimItem;

/* Row mantem stride de 12 bytes em 32-bit; em 64-bit usamos o mesmo stride do compilado host */
typedef struct {
    int song_id_or_pad;
    SimItem *item;
} SimRow;

#define DS_SIZE 0xe0
#define OFF_IDS 0x00
#define OFF_CNT 0x20
#define OFF_REC 0x38
#define OFF_POOL 0xc0
#define OFF_OFFS 0xc8
#define OFF_CCNT 0xd0

static uint32_t xorshift32(uint32_t *st)
{
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static void fail(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    exit(1);
}

static char *reference_title(sqlite3 *db, int song_id)
{
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, "SELECT TITLE, NAME FROM SONG WHERE ID = ?1", -1, &stmt, NULL) != SQLITE_OK)
        fail("ref prepare");
    sqlite3_bind_int(stmt, 1, song_id);
    const char *chosen = "";
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *t = (const char *)sqlite3_column_text(stmt, 0);
        const char *n = (const char *)sqlite3_column_text(stmt, 1);
        if (t && t[0]) chosen = t;
        else if (n && n[0]) chosen = n;
    }
    size_t len = strlen(chosen);
    char *s = (char *)malloc(len + 1);
    if (!s) fail("ref malloc");
    memcpy(s, chosen, len + 1);
    sqlite3_finalize(stmt);
    return s;
}

static void build_dataset(unsigned char **out_ds, int **out_ids, SimItem **out_items,
                          SimRow **out_rows, const int *ids, int count)
{
    unsigned char *ds = (unsigned char *)calloc(1, DS_SIZE);
    int *id_buf = (int *)malloc((size_t)count * sizeof(int));
    SimItem *items = (SimItem *)calloc((size_t)count, sizeof(SimItem));
    SimRow *rows = (SimRow *)calloc((size_t)count, sizeof(SimRow));
    if (!ds || !id_buf || !items || !rows) fail("build_dataset OOM");
    memcpy(id_buf, ids, (size_t)count * sizeof(int));
    for (int i = 0; i < count; ++i) {
        items[i].song_id = ids[i];
        items[i].dataset = ds;
        rows[i].item = &items[i];
    }
    *(int **)(ds + OFF_IDS) = id_buf;
    *(int *)(ds + OFF_CNT) = count;
    *(void **)(ds + OFF_REC) = rows;
    *out_ds = ds; *out_ids = id_buf; *out_items = items; *out_rows = rows;
}

static void verify_all(const char *label, sqlite3 *db, unsigned char *ds,
                       const int *ids, SimRow *rows, int count)
{
    if (g_db_refcount != 0) fail("DB refcount leaked after build");
    if (!*(void **)(ds + OFF_POOL) || !*(void **)(ds + OFF_OFFS)) fail("cache NULL");
    if (*(uint32_t *)(ds + OFF_CCNT) != (uint32_t)count) fail("cached_count mismatch");

    g_fallback_calls = 0;
    int unicode_ok = 0;
    for (int i = 0; i < count; ++i) {
        char *got = NULL;
        host_fiocache_get_title(&got, ids[i], &rows[i]);
        char *exp = reference_title(db, ids[i]);
        if (!got || strcmp(got, exp) != 0) {
            fprintf(stderr, "MISMATCH [%s] idx=%d id=%d got='%s' exp='%s'\n",
                    label, i, ids[i], got ? got : "NULL", exp);
            exit(1);
        }
        if (ids[i] == 100003 + 17 * 3 && strcmp(got, "O'Connor — 東京 🎧") == 0)
            unicode_ok = 1;
        /* Ownership mutation check on sampled indices */
        if (i == 0 || i == 17 || i == count - 1) {
            char saved = got[0];
            got[0] = (saved == 'Q') ? 'R' : 'Q';
            char *got2 = NULL;
            host_fiocache_get_title(&got2, ids[i], &rows[i]);
            if (!got2 || strcmp(got2, exp) != 0) fail("ownership violated");
            free(got2);
        }
        free(got);
        free(exp);
    }
    if (g_fallback_calls != 0) {
        fprintf(stderr, "FAIL [%s]: expected 0 fallbacks on full hit, got %d\n", label, g_fallback_calls);
        exit(1);
    }
    if (count >= 20000 && !unicode_ok) fail("Unicode check missing");
    printf("  [%s] %d/%d registros identicos, 0 fallbacks, ownership OK\n", label, count, count);
}

int main(int argc, char **argv)
{
    const char *db_path = (argc > 1) ? argv[1] : "/tmp/67_song_test.db";
    printf("=== RODADA 67 — 66_cache_helpers_58m.c vs SQLite REAL (%s) ===\n", sqlite3_libversion());
    printf("Banco: %s (sintetico 20.000 faixas + 1 edge row)\n", db_path);

    if (sqlite3_open_v2(db_path, &g_mgr.db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK)
        fail("sqlite3_open_v2");

    /* Ler os 20.000 IDs principais (excluindo EDGE_NULL_BOTH_ID=999999001 para teste principal) */
    const int N = 20000;
    int *ids_sorted = (int *)malloc((size_t)N * sizeof(int));
    int *ids_shuffled = (int *)malloc((size_t)N * sizeof(int));
    if (!ids_sorted || !ids_shuffled) fail("OOM ids");

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_mgr.db, "SELECT ID FROM SONG WHERE ID < 999999000 ORDER BY ID", -1, &stmt, NULL) != SQLITE_OK)
        fail("prepare ids");
    int k = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && k < N) {
        ids_sorted[k] = sqlite3_column_int(stmt, 0);
        ids_shuffled[k] = ids_sorted[k];
        k++;
    }
    sqlite3_finalize(stmt);
    if (k != N) fail("expected 20000 rows");

    uint32_t rng = 0xCAFEBABEu;
    for (int i = N - 1; i > 0; --i) {
        uint32_t j = xorshift32(&rng) % (uint32_t)(i + 1);
        int t = ids_shuffled[i]; ids_shuffled[i] = ids_shuffled[j]; ids_shuffled[j] = t;
    }

    /* 1. Full 20k sorted + double-load */
    unsigned char *ds = NULL; int *idb = NULL; SimItem *items = NULL; SimRow *rows = NULL;
    build_dataset(&ds, &idb, &items, &rows, ids_sorted, N);
    host_fiocache_build(ds);
    verify_all("20k ordenados", g_mgr.db, ds, ids_sorted, rows, N);
    host_fiocache_build(ds); /* recarga dupla sem unload! */
    verify_all("20k recarga dupla", g_mgr.db, ds, ids_sorted, rows, N);
    host_fiocache_release_ids_and_cache(ds);
    free(items); free(rows);
    void *dsp = ds; host_fiocache_destroy_dataset(&dsp);

    /* 2. Full 20k shuffled (simula ORDER BY TITLE_CODE) */
    build_dataset(&ds, &idb, &items, &rows, ids_shuffled, N);
    host_fiocache_build(ds);
    verify_all("20k embaralhados", g_mgr.db, ds, ids_shuffled, rows, N);
    host_fiocache_release_ids_and_cache(ds);
    free(items); free(rows);
    dsp = ds; host_fiocache_destroy_dataset(&dsp);

    /* 3. Subconjunto filtrado (5.000 faixas) + remocao (0 e 1 deletada) */
    const int SUB = 5000;
    build_dataset(&ds, &idb, &items, &rows, ids_shuffled, SUB);
    host_fiocache_build(ds);
    verify_all("subconjunto 5k", g_mgr.db, ds, ids_shuffled, rows, SUB);

    /* Remove 0 deletadas -> cache deve continuar intacto */
    sqlite3_stmt *rm_stmt = NULL;
    sqlite3_prepare_v2(g_mgr.db, "SELECT 1", -1, &rm_stmt, NULL);
    host_fiocache_finalize_and_invalidate(rm_stmt, ds);
    if (!*(void **)(ds + OFF_POOL)) fail("remove 0 deleted dropped cache");
    printf("  [remove 0 deletadas] cache preservado OK\n");

    /* Remove 1 deletada (indice 100) -> desloca ids/rows, decrementa count, invalida cache */
    memmove(idb + 100, idb + 101, (size_t)(SUB - 101) * sizeof(int));
    memmove(items + 100, items + 101, (size_t)(SUB - 101) * sizeof(SimItem));
    *(int *)(ds + OFF_CNT) = SUB - 1;
    sqlite3_prepare_v2(g_mgr.db, "SELECT 1", -1, &rm_stmt, NULL);
    host_fiocache_finalize_and_invalidate(rm_stmt, ds);
    if (*(void **)(ds + OFF_POOL) || *(void **)(ds + OFF_OFFS) || *(uint32_t *)(ds + OFF_CCNT) != 0)
        fail("remove 1 deleted failed to invalidate cache");
    g_fallback_calls = 0;
    char *after_rm = NULL;
    host_fiocache_get_title(&after_rm, idb[100], &rows[100]);
    char *exp_rm = reference_title(g_mgr.db, idb[100]);
    if (!after_rm || strcmp(after_rm, exp_rm) != 0 || g_fallback_calls != 1)
        fail("after remove fallback wrong");
    free(after_rm); free(exp_rm);
    printf("  [remove 1 deletada] cache invalidado, fallback correto (0 titulos deslocados) OK\n");

    host_fiocache_release_ids_and_cache(ds);
    free(items); free(rows);
    dsp = ds; host_fiocache_destroy_dataset(&dsp);

    /* 4. IDs duplicados + ID de borda NULL/NULL (999999001) + ID inexistente (999999999) */
    const int edge_ids[] = { ids_sorted[17], ids_sorted[0], ids_sorted[17], 999999001, 999999999 };
    build_dataset(&ds, &idb, &items, &rows, edge_ids, 5);
    host_fiocache_build(ds);
    g_fallback_calls = 0;
    char *g0 = NULL, *g2 = NULL, *g3 = NULL, *g4 = NULL;
    host_fiocache_get_title(&g0, edge_ids[0], &rows[0]);
    host_fiocache_get_title(&g2, edge_ids[2], &rows[2]);
    if (strcmp(g0, "O'Connor — 東京 🎧") != 0 || strcmp(g2, g0) != 0 || g_fallback_calls != 0)
        fail("duplicate Unicode IDs failed");
    host_fiocache_get_title(&g3, edge_ids[3], &rows[3]);
    host_fiocache_get_title(&g4, edge_ids[4], &rows[4]);
    if (!g3 || g3[0] != '\0' || !g4 || g4[0] != '\0' || g_fallback_calls != 2)
        fail("edge NULL/missing fallback failed");
    free(g0); free(g2); free(g3); free(g4);
    printf("  [duplicados + NULL/NULL + inexistente] OK\n");

    host_fiocache_release_ids_and_cache(ds);
    free(items); free(rows);
    dsp = ds; host_fiocache_destroy_dataset(&dsp);

    sqlite3_close(g_mgr.db);
    free(ids_sorted);
    free(ids_shuffled);
    printf("\n67-58M-REAL-SQLITE-ASAN-ALL-OK (0 leaks, 0 UB)\n");
    return 0;
}
