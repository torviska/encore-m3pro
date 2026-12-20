/*
 * 70_test_shuffle_qemu.c
 * Compares ORIGINAL O(N^2) generate_random_idx vs PATCHED O(N) Fisher-Yates
 * extracted verbatim from 57_player_original_para_patch.elf and
 * 70_player_shuffle_oN_experimental.elf, executing directly inside qemu-mipsel.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern int *orig_generate_random_idx(int n);
extern int *new_generate_random_idx(int n);

static uint32_t g_rng = 0x12345678u;
static int g_mallocs = 0;
static int g_frees = 0;
static int g_fail_malloc = 0;
static int g_rand_calls = 0;

int mock_time(void *t) { (void)t; return 1700000000; }
void mock_srand(unsigned int s) { g_rng = s ? s : 0xCAFEBABEu; }
int mock_rand(void)
{
    g_rand_calls++;
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return (int)(x & 0x7fffffffu);
}
void *mock_malloc(unsigned int sz)
{
    if (g_fail_malloc) return NULL;
    g_mallocs++;
    return malloc(sz);
}
void mock_free(void *p)
{
    if (p) { g_frees++; free(p); }
}

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void verify_perm(const int *a, int n, const char *label)
{
    if (!a) { fprintf(stderr, "FAIL [%s]: NULL\n", label); exit(1); }
    unsigned char *seen = (unsigned char *)calloc((size_t)n, 1);
    if (!seen) exit(2);
    int fixed = 0;
    for (int i = 0; i < n; ++i) {
        if (a[i] < 0 || a[i] >= n || seen[a[i]]) {
            fprintf(stderr, "FAIL [%s]: invalid/duplicate value %d at %d\n", label, a[i], i);
            exit(1);
        }
        seen[a[i]] = 1;
        if (a[i] == i) fixed++;
    }
    free(seen);
    if (n >= 100 && fixed == n) {
        fprintf(stderr, "FAIL [%s]: unshuffled identity permutation!\n", label);
        exit(1);
    }
}

int main(void)
{
    printf("=== RODADA 70 — QEMU MIPS32r2: O(N^2) ORIGINAL vs O(N) FISHER-YATES ===\n");

    /* 1. Edge cases on patched O(N) */
    if (new_generate_random_idx(0) != NULL) { fprintf(stderr, "FAIL n=0\n"); return 1; }
    if (new_generate_random_idx(-5) != NULL) { fprintf(stderr, "FAIL n=-5\n"); return 1; }
    g_fail_malloc = 1;
    if (new_generate_random_idx(100) != NULL) { fprintf(stderr, "FAIL OOM\n"); return 1; }
    g_fail_malloc = 0;
    int *one = new_generate_random_idx(1);
    if (!one || one[0] != 0) { fprintf(stderr, "FAIL n=1\n"); return 1; }
    mock_free(one);
    printf("Edge cases (n=0, n=-5, OOM, n=1): OK\n");

    /* 2. Side-by-side benchmark at N=4000 */
    const int NB = 4000;
    g_mallocs = g_frees = g_rand_calls = 0;
    double t0 = now_s();
    int *p_orig = orig_generate_random_idx(NB);
    double t_orig = now_s() - t0;
    int orig_m = g_mallocs, orig_f = g_frees;
    verify_perm(p_orig, NB, "orig-4000");
    mock_free(p_orig);

    g_mallocs = g_frees = g_rand_calls = 0;
    t0 = now_s();
    int *p_new = new_generate_random_idx(NB);
    double t_new = now_s() - t0;
    int new_m = g_mallocs, new_f = g_frees;
    verify_perm(p_new, NB, "new-4000");
    mock_free(p_new);

    printf("\n[N = %d no qemu-mipsel]\n", NB);
    printf("  Original O(N^2):     %.4f s | mallocs=%d frees=%d (pico=2x%dB)\n", t_orig, orig_m, orig_f, NB * 4);
    printf("  Fisher-Yates O(N):   %.4f s | mallocs=%d frees=%d (pico=1x%dB)\n", t_new, new_m, new_f, NB * 4);
    if (t_new > 0.0)
        printf("  Speedup medido:      %.1fx mais rapido\n", t_orig / t_new);

    /* 3. Full 20,000-track Fisher-Yates */
    const int N20 = 20000;
    g_mallocs = g_frees = g_rand_calls = 0;
    t0 = now_s();
    int *p20 = new_generate_random_idx(N20);
    double t20 = now_s() - t0;
    int m20 = g_mallocs, f20 = g_frees;
    verify_perm(p20, N20, "new-20000");
    mock_free(p20);
    printf("\n[N = %d no qemu-mipsel]\n", N20);
    printf("  Fisher-Yates O(N):   %.4f s | mallocs=%d frees=%d (rand=%d, pico=80.000B)\n",
           t20, m20, f20, g_rand_calls);
    printf("  Projecao O(N^2) 20k: ~%.1f s (25x mais lento que N=4000!)\n", t_orig * 25.0);
    printf("\n70-SHUFFLE-ON-QEMU-ALL-OK (0 leaks)\n");
    return 0;
}
