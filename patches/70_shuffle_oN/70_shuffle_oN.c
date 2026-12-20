/*
 * 70_shuffle_oN.c
 *
 * In-place O(N) Fisher-Yates replacement for generate_random_idx (0x00463e4c..0x00463fe8, 412B).
 * Strictly isolated from Candidate 58M (title cache).
 *
 * Fixes:
 *  1) Replaces O(N^2) left-shift (~100M copies / 400 MB moved for N=20,000)
 *     with O(N) Fisher-Yates (~20k swaps, ~5,000x fewer ops).
 *  2) Eliminates second malloc(n * 4) temporary buffer (saves 80 KB peak for 20k).
 *  3) Adds null/bounds checks for n <= 0, overflow, and malloc() == NULL.
 *  4) Fits completely inside original 412-byte function body (0 cave, 0 PT_LOAD change).
 */

typedef unsigned int u32;

extern int time(void *tloc);
extern void srand(u32 seed);
extern void *malloc(u32 size);
extern int rand(void);

int *generate_random_idx(int n)
{
    int *out;
    int i;

    if (n <= 0 || (u32)n > 0x3fffffffu)
        return (int *)0;

    out = (int *)malloc((u32)n * 4u);
    if (!out)
        return (int *)0;

    for (i = 0; i < n; ++i)
        out[i] = i;

    if (n > 1) {
        srand((u32)time((void *)0));
        for (i = n - 1; i > 0; --i) {
            u32 j = (u32)rand() % (u32)(i + 1);
            int tmp = out[i];
            out[i] = out[j];
            out[j] = tmp;
        }
    }

    return out;
}
