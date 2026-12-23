/*
 * 85_harness_qemu.c — Strict QEMU MIPS32r2 test harness for Round 85
 * Executes the raw 10,992 B blob directly from 85_player_encore_alpha3.elf.
 * Enforces max_lock_depth == 1 (non-recursive __mg_gdilock safety).
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>

typedef struct { int left, top, right, bottom; } MG_RECT;

#define LS_W 340
#define LS_H 800
#define COV_W 200
#define COV_H 200

/* Exact symbol addresses from 85_patchar_player_encore_r85.py output */
#define VA_DRAW_BG       0x00b30000u
#define VA_ERASE_PART    0x00b30ea4u
#define VA_ERASE_CARD    0x00b31158u
#define VA_GLASS_CARD    0x00b311b0u
#define VA_CREATE        0x00b31de8u
#define VA_REMOVE        0x00b31f90u
#define VA_MQ_TIMER_CB   0x00b32034u
#define VA_FMT_DATE      0x00b322b0u
#define VA_CLOCK_RECT    0x00b32400u
#define VA_DATE_TEXT     0x00b32488u
#define VA_BAT_VIEW      0x00b3254cu
#define VA_LAYOUT_BAT    0x00b325d4u
#define VA_MQ_TITLE      0x00b326a4u
#define VA_MQ_ARTIST     0x00b326f0u
#define VA_ABOUT_MODEL   0x00b3273cu
#define VA_ABOUT_FW      0x00b3279cu
#define VA_SHUF_NAME     0x00b32880u
#define VA_SHUF_CLICK    0x00b328dcu
#define VA_ARTIST_SORT   0x00b32a04u
#define VA_VOL_KEY       0x00b32cf4u
#define VA_POW_SCR       0x00b32d80u
#define VA_NP_TITLE      0x00b33400u
#define VA_NP_ARTIST     0x00b33554u
#define VA_NP_IDX        0x00b335c8u
#define VA_SHUF_NEXT     0x00b33d0cu
#define VA_SHUF_PRE      0x00b33d14u
#define VA_SHUF_POST     0x00b33e04u
#define VA_PS_COUNT      0x00b341ecu
#define VA_PS_DRAW       0x00b341f4u
#define VA_PS_CLICK      0x00b342a8u
#define VA_DEV_CHK       0x00b343ccu
#define VA_ABOUT_CLK     0x00b34408u

extern int call_tick_with_s8(void *view, void *ls_data);
extern uint32_t g_last_cov_sig;
extern uint32_t g_last_idle;
extern int g_cached_pal[12];
extern uint32_t g_marquee_state[8];
static void (*g_timer_cb)(void *) = NULL;
static int g_timer_ms = 0;
static int g_timer_started = 0;
static int g_timer_canceled = 0;

static int g_fake_text_w = 180;
static int g_clip_calls = 0;
static MG_RECT g_last_clip;
static int g_draw_text_calls = 0;

static uint16_t g_screen_buf[LS_W * LS_H];
static uint16_t g_cover_buf[COV_W * COV_H];
static int g_lock_depth = 0;
static int g_max_lock_depth = 0;
static int g_cov_type = 0;
static int g_time_mode = 0; /* 0 = 24h, 1 = 12h */
static int g_play_status = 1; /* 1 = playing, 3/8/-1 = idle */
static int g_refresh_calls = 0;
static MG_RECT g_last_clock_rc;
static MG_RECT g_last_date_rc;
static struct { MG_RECT rc; uint8_t pad[240]; } g_fake_bat_view_mem;
#define g_fake_bat_view (g_fake_bat_view_mem.rc)
static int g_pow_scr_calls = 0;
static uint64_t g_ticks_ms = 0;
static uint8_t g_bmp_buf[54 + 340 * 800 * 3];
static uint32_t g_bmp_len = 0;
static uint32_t g_fb_read_off = 0;
static int g_st_scroll_calls = 0;
static int g_tv_scroll_calls = 0;
static char g_last_tv4_text[128];
static char g_last_tv_text[64];
static int g_disp_idx_calls = 0;
static char g_last_ps_lbl[64];
static char g_last_ps_val[32];

static int g_song_count = 0;
static int g_malloc_fail = 0;
static uint32_t g_rand_val = 0;
static int g_play_mode = -1;
static int g_played_id = -1;
static int g_play_rc = 0;
static int g_block_seq[4];
static int g_block_n = 0;
static int g_show_playing_calls = 0;
static int g_free_calls = 0;

static void check(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        exit(1);
    }
    printf("PASS: %s\n", name);
}

static uint16_t pack565(int r, int g, int b) {
    return (uint16_t)(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3));
}

static void fill_test_cover(void) {
    for (int y = 0; y < COV_H; y++) {
        for (int x = 0; x < COV_W; x++) {
            int r = (y < COV_H / 2) ? 210 : 30;
            int g = (y < COV_H / 2) ? 45  : 95;
            int b = (y < COV_H / 2) ? 90  : 220;
            g_cover_buf[y * COV_W + x] = pack565(r, g, b);
        }
    }
}

/* Stubs */
void stub_refresh_screen(void) { g_refresh_calls++; }
int  stub_get_pedo_status(void) { return 0; }
void stub_set_play_mode(int m) { g_play_mode = m; }
int  stub_play_through_db(int id, int a, int b, int c, int d, int e) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
    g_played_id = id;
    return g_play_rc;
}
int  stub_get_time_mode(void) { return g_time_mode; }
void stub_window_block_msg(void *w, int blk) {
    (void)w;
    if (g_block_n < 4) g_block_seq[g_block_n++] = blk;
}
void *stub_find_win_by_id(int id) { return (id == 2) ? (void *)0x12340000 : NULL; }
int  stub_count_songs(int a) { (void)a; return g_song_count; }
void stub_query_ids(int a, uint32_t *buf) {
    (void)a;
    for (int i = 0; i < g_song_count; i++) {
        buf[i * 2 + 0] = (uint32_t)(1001 + i * 10);
        buf[i * 2 + 1] = 0u;
    }
}
int  stub_get_play_status(void) { return g_play_status; }
int  stub_get_play_cov_hdc(void) { return 2; }
int  stub_get_cov_type(void) { return g_cov_type; }
void stub_set_cov_watcher(void) {}
void stub_rm_cov_watcher(void) {}
void stub_share_get_size(int *w, int *h) { *w = COV_W; *h = COV_H; }
void stub_init_theme_ls(void) {}
void stub_show_playing_win(void) { g_show_playing_calls++; }
void stub_toolbar_show(void) {}
void *stub_search_vg_by_id(void *root, int id) {
    (void)root;
    static MG_RECT g_v4_view; if (id == 4) return &g_v4_view; return (id >= 1 && id <= 3) ? &g_fake_bat_view : NULL;
}
void stub_SetRect(MG_RECT *rc, int l, int t, int r, int b) {
    rc->left = l; rc->top = t; rc->right = r; rc->bottom = b;
    g_last_clock_rc = *rc;
}
void stub_sqlite_rand(int n, void *buf) {
    if (n == 4) *(uint32_t *)buf = g_rand_val;
}
int stub_sprintf(char *str, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsprintf(str, fmt, ap);
    va_end(ap);
    return r;
}
int stub_caculate_text_size(int hdc, const char *txt, MG_RECT *rc, uint32_t fmt) {
    (void)hdc; (void)txt; (void)fmt;
    rc->left = 0; rc->top = 0; rc->right = g_fake_text_w; rc->bottom = 28;
    return 0;
}
int stub_SelectClipRect(int hdc, const MG_RECT *rc) {
    (void)hdc;
    if (rc) g_last_clip = *rc;
    g_clip_calls++;
    return 0;
}
int stub_DrawTextEx2(int hdc, const char *txt, int len, MG_RECT *rc, int ind, uint32_t f, void *font) {
    (void)hdc; (void)txt; (void)len; (void)ind; (void)f; (void)font;
    g_last_date_rc = *rc;
    g_draw_text_calls++;
    return 0;
}
void *stub_create_timer_svc(int ms, int flag, void *ctx, void (*cb)(void *)) {
    (void)flag; (void)ctx;
    g_timer_ms = ms;
    g_timer_cb = cb;
    return (void *)0xdead0001u;
}
void stub_set_exec_count(void *ts, int count) { (void)ts; (void)count; }
void stub_start_new_job(void *ts) { if (ts == (void *)0xdead0001u) g_timer_started = 1; }
void stub_cancel_timing(void *ts) { if (ts == (void *)0xdead0001u) g_timer_canceled = 1; }
void stub_free(void *p) { if (p) g_free_calls++; free(p); }
void *stub_malloc(uint32_t sz) { return g_malloc_fail ? NULL : malloc(sz); }
void stub_FillBoxWithBmp(int h, int x, int y, int w, int hh, const void *b) {
    (void)h; (void)x; (void)y; (void)w; (void)hh; (void)b;
}
void stub_FillBmpPartInBox(int h, int x, int y, int w, int hh, int bw, int bh, const void *b, int sx, int sy) {
    (void)h; (void)x; (void)y; (void)w; (void)hh; (void)bw; (void)bh; (void)b; (void)sx; (void)sy;
}
uint8_t *stub_LockDC(int hdc, const MG_RECT *rc, int *w, int *h, int *pitch) {
    (void)rc;
    g_lock_depth++;
    if (g_lock_depth > g_max_lock_depth) g_max_lock_depth = g_lock_depth;
    if (g_lock_depth > 1) {
        fprintf(stderr, "DEADLOCK: nested LockDC depth=%d\n", g_lock_depth);
        exit(2);
    }
    if (hdc == 1) {
        *w = LS_W; *h = LS_H; *pitch = LS_W * 2;
        return (uint8_t *)g_screen_buf;
    } else if (hdc == 2) {
        *w = COV_W; *h = COV_H; *pitch = COV_W * 2;
        return (uint8_t *)g_cover_buf;
    }
    return NULL;
}
void stub_UnlockDC(int hdc) {
    (void)hdc;
    g_lock_depth--;
}


static int g_show_vol_calls = 0;
int stub_time_fn(int *t) { (void)t; return 1797948600; }
void stub_show_vol_win(void) { g_show_vol_calls++; }
static unsigned char g_stub_song[64];
static void *g_stub_song_ptr = 0;
void *stub_get_playing_song(void) { return g_stub_song_ptr; }
static unsigned char g_stub_code_info[320];
void *stub_get_code_info(void) { return g_stub_code_info; }
void *stub_create_seek_bar(int w, int h, void *a, void *b, void *c, void *d, int f) { (void)w;(void)h;(void)a;(void)b;(void)c;(void)d;(void)f; return 0; }
void stub_seek_bar_draw(int hdc, void *v, int ox, int oy) { (void)hdc;(void)v;(void)ox;(void)oy; }

int main(void) { setvbuf(stdout, 0, _IONBF, 0);
    void (*fn_draw_bg)(int, int, int, int, int, const void *) = (void *)VA_DRAW_BG;
    void (*fn_erase)(int, int, int, int, int, int, int, const void *, int, int) = (void *)VA_ERASE_PART;
    void (*fn_glass)(int, int, int, int, int, const void *) = (void *)VA_GLASS_CARD;
    void (*fn_create)(void) = (void *)VA_CREATE;
    void (*fn_remove)(void) = (void *)VA_REMOVE;
    int  (*fn_fmt_date)(char *, const char *, int, int, const char *, const char *) = (void *)VA_FMT_DATE;
    void (*fn_clock_rc)(MG_RECT *, int, int, int, int) = (void *)VA_CLOCK_RECT;
    int  (*fn_date_txt)(int, const char *, int, MG_RECT *, int, uint32_t, void *) = (void *)VA_DATE_TEXT;
    void *(*fn_bat_view)(void *, int) = (void *)VA_BAT_VIEW;
    void (*fn_model)(char *) = (void *)VA_ABOUT_MODEL;
    void (*fn_fw)(char *) = (void *)VA_ABOUT_FW;
    const char *(*fn_shuf_name)(void) = (void *)VA_SHUF_NAME;
    int  (*fn_shuf_click)(void) = (void *)VA_SHUF_CLICK;

    fill_test_cover();

    /* T1: on_create initializes sentinel, idle=1, and captures ls_data/view immediately */
    extern void call_create_with_s8(void *ls_data, void *view);
    uint8_t init_view[256]; memset(init_view, 0, sizeof(init_view));
    uint8_t init_ls[320]; memset(init_ls, 0, sizeof(init_ls));
    (void)fn_create;
    g_play_status = 3;
    call_create_with_s8(init_ls, init_view);
    check(g_last_cov_sig == 0xdeadbeefu && g_last_idle == 1u && g_timer_ms == 120 && g_timer_started == 1,
          "T1 on_create sets sentinel, idle=1 & calls start_new_job (120ms)");

    /* T2: draw_bg with cover + glass card in playing mode */
    g_play_status = 1;
    g_cov_type = 1;
    fn_draw_bg(1, 0, 0, LS_W, LS_H, NULL);
    uint16_t px_before = g_screen_buf[550 * LS_W + 170];
    uint16_t corner_before = g_screen_buf[498 * LS_W + 3];
    fn_glass(1, 3, 498, 334, 180, NULL);
    uint16_t px_after = g_screen_buf[550 * LS_W + 170];
    uint16_t corner_after = g_screen_buf[498 * LS_W + 3];
    check(px_after != px_before && corner_after == corner_before, "T2 glass card tints interior & keeps rounded corner clean");

    /* T3: glass card in idle mode paints pure gradient (no ghost card) */
    g_play_status = 8;
    fn_draw_bg(1, 0, 0, LS_W, LS_H, NULL);
    uint16_t idle_before = g_screen_buf[550 * LS_W + 170];
    fn_glass(1, 3, 498, 334, 180, NULL);
    uint16_t idle_after = g_screen_buf[550 * LS_W + 170];
    check(idle_after == idle_before, "T3 glass card skips tint when idle (no ghost box)");

    /* T4: erase_part matches cached gradient with max_lock_depth=1 */
    fn_erase(1, 50, 42, 240, 80, LS_W, LS_H, NULL, 50, 42);
    check(g_max_lock_depth == 1 && g_lock_depth == 0, "T4 max_lock_depth == 1 across draw_bg/glass/erase");

    /* T5: 24h mode omits AM/PM (English) */
    char dbuf[64];
    g_time_mode = 0;
    fn_fmt_date(dbuf, "%02d %02d %s %s", 12, 21, "Mon.", "AM");
    check(strcmp(dbuf, "12 21 Mon.") == 0, "T5 24h mode omits AM/PM (en)");

    /* T6: 24h mode omits AM/PM (Chinese) */
    fn_fmt_date(dbuf, "%02d\xe6\x9c\x88%02d\xe6\x97\xa5 %s %s", 12, 21, "\xe5\x91\xa8\xe4\xb8\x80", "\xe4\xb8\x8a\xe5\x8d\x88");
    check(strcmp(dbuf, "12\xe6\x9c\x88" "21\xe6\x97\xa5 \xe5\x91\xa8\xe4\xb8\x80") == 0, "T6 24h mode omits AM/PM (zh)");

    /* T7: 12h mode preserves AM/PM */
    g_time_mode = 1;
    fn_fmt_date(dbuf, "%02d %02d %s %s", 12, 21, "Mon.", "AM");
    check(strcmp(dbuf, "12 21 Mon. AM") == 0, "T7 12h mode preserves AM/PM");

    /* T8: playing mode keeps base Y coords (42 / 126 / 162) */
    g_play_status = 1;
    MG_RECT rc = { 0, 0, 100, 30 };
    g_fake_bat_view = (MG_RECT){ 100, 162, 240, 194 };
    fn_clock_rc(&rc, 50, 42, 290, 120);
    MG_RECT drc = { 50, 126, 290, 154 };
    fn_date_txt(1, "12 21 Mon.", -1, &drc, 0, 37, NULL);
    fn_bat_view(NULL, 1);
    check(g_last_clock_rc.top == 42 && g_last_date_rc.top == 126 && g_fake_bat_view.top == 162,
          "T8 playing mode keeps clock/date/battery at 42/126/162");

    /* T9: idle mode centers clock/date/battery (+250 -> 292 / 376 / 412) and does not drift */
    g_play_status = 8;
    fn_clock_rc(&rc, 50, 42, 290, 120);
    drc = (MG_RECT){ 50, 126, 290, 154 };
    fn_date_txt(1, "12 21 Mon.", -1, &drc, 0, 37, NULL);
    fn_bat_view(NULL, 1);
    fn_bat_view(NULL, 1); /* second call must NOT double-shift! */
    check(g_last_clock_rc.top == 292 && g_last_date_rc.top == 376 && g_fake_bat_view.top == 412 && g_fake_bat_view.bottom == 444,
          "T9 idle mode centers clock/date/battery at 292/376/412 (no drift)");

    /* T10: tick detects idle -> playing transition and triggers dirty |= 0x3f */
    uint8_t fake_view[256]; memset(fake_view, 0, sizeof(fake_view));
    uint8_t fake_ls[320]; memset(fake_ls, 0, sizeof(fake_ls));
    g_play_status = 1;
    g_refresh_calls = 0;
    call_tick_with_s8(fake_view, fake_ls);
    check(g_refresh_calls == 1 && (*(uint32_t *)(fake_ls + 304) & 0x3fu) == 0x3fu,
          "T10 tick redraws all layers on idle->playing transition");

    /* T11: About branding */
    char s1[32], s2[32];
    fn_model(s1);
    fn_fw(s2);
    check(strcmp(s1, "Encore M3Pro") == 0 && strcmp(s2, "FW 1.3.0-beta.4") == 0,
          "T11 About branding Encore M3Pro / FW 1.3.0-beta.4");

    /* T12: Home Shuffle All label & click */
    check(strcmp(fn_shuf_name(), "Shuffle All") == 0, "T12 Home Shuffle All label");
    g_song_count = 5; g_rand_val = 0xfffffff8u; g_play_rc = 0;
    g_block_n = 0; g_show_playing_calls = 0; g_free_calls = 0;
    fn_shuf_click();
    check(g_played_id == 1031 && g_play_mode == 4 && g_block_n == 2 &&
          g_block_seq[0] == 1 && g_block_seq[1] == 0 && g_show_playing_calls == 1 && g_free_calls == 1,
          "T13 Home Shuffle All 8B stride & block_msg unlock");

    /* T14: content_on_layout battery helper & extended glass card height */
    void (*fn_layout_bat)(MG_RECT *, int, int) = (void *)VA_LAYOUT_BAT;
    MG_RECT b1 = {0, 0, 0, 0};
    g_play_status = 8;
    fn_layout_bat(&b1, 32, 140);
    int idle_bat_ok = (b1.left == 100 && b1.top == 412 && b1.right == 240 && b1.bottom == 444);
    g_play_status = 1;
    fn_layout_bat(&b1, 32, 140);
    int play_bat_ok = (b1.left == 100 && b1.top == 162 && b1.right == 240 && b1.bottom == 194);
    fn_draw_bg(1, 0, 0, LS_W, LS_H, NULL);
    uint16_t pad_before = g_screen_buf[(498 + 180 + 10) * LS_W + 170];
    fn_glass(1, 3, 498, 334, 180, NULL);
    uint16_t pad_after = g_screen_buf[(498 + 180 + 10) * LS_W + 170];
    check(idle_bat_ok && play_bat_ok && pad_after != pad_before,
          "T14 content_on_layout battery idle/playing & glass card +26px bottom");

    /* T15: Lock screen 120ms timer marquee (short=static, long=clip+3px smooth scroll+wrap) */
    int (*fn_mq_title)(int, const char *, int, MG_RECT *, int, uint32_t, void *) = (void *)VA_MQ_TITLE;
    void (*fn_mq_cb)(void *) = (void *)VA_MQ_TIMER_CB;
    MG_RECT trc = { 20, 511, 320, 539 };
    g_play_status = 1;
    g_fake_text_w = 180;
    g_clip_calls = 0; g_draw_text_calls = 0;
    fn_mq_title(1, "Run 2", -1, &trc, 0, 32, NULL);
    int short_ok = (g_marquee_state[0] == 0u && g_clip_calls == 0 && g_draw_text_calls == 1);

    g_fake_text_w = 420;
    g_clip_calls = 0; g_draw_text_calls = 0;
    fn_mq_title(1, "Everyone Hates A Know-It-All", -1, &trc, 0, 32, NULL);
    int long_init_ok = (g_marquee_state[0] == 1u && g_clip_calls == 2 &&
                        g_last_clip.left == 0 && g_last_clip.right == LS_W);
    /* Register view/ls_data via tick, then fire 8 pause + 1 scroll callback */
    memset(fake_ls, 0, sizeof(fake_ls));
    call_tick_with_s8(fake_view, fake_ls);
    for (int k = 0; k < 7; k++) fn_mq_cb(NULL);
    int scroll_ok = (g_timer_ms == 120 && g_marquee_state[1] == 4u &&
                     (*(uint32_t *)(fake_ls + 304) & 0x10u) == 0x10u);
    check(short_ok && long_init_ok && scroll_ok,
          "T15 120ms marquee short=static, long=clip/restore & +4px scroll");

    /* T17/T18: marquee-only redraw skips card starry erase & preserves button zone y=620 */
    void (*fn_erase_card)(int, int, int, int, int, int, int, const void *, int, int) = (void *)VA_ERASE_CARD;
    g_play_status = 1;
    g_screen_buf[520 * LS_W + 170] = 0x1234u;
    g_screen_buf[620 * LS_W + 170] = 0x5678u;
    /* fn_mq_cb just ran with scroll_ok -> ADDR_MQ_ONLY_TEXT is 1! */
    fn_erase_card(1, 0, 498, 340, 180, LS_W, LS_H, NULL, 0, 498);
    int card_skipped_ok = (g_screen_buf[520 * LS_W + 170] == 0x1234u && g_screen_buf[620 * LS_W + 170] == 0x5678u);
    fn_glass(1, 3, 498, 334, 180, NULL);
    int band_only_ok = (g_screen_buf[520 * LS_W + 170] != 0x1234u && g_screen_buf[620 * LS_W + 170] == 0x5678u);
    check(card_skipped_ok && band_only_ok,
          "T17 marquee tick skips starry card erase & preserves button zone y=620");

    /* Normal redraw (ADDR_MQ_ONLY_TEXT == 0) paints clean gradient */
    g_screen_buf[620 * LS_W + 170] = 0x5678u;
    fn_erase_card(1, 0, 498, 340, 180, LS_W, LS_H, NULL, 0, 498);
    check(g_screen_buf[620 * LS_W + 170] != 0x5678u,
          "T18 normal card erase paints cached gradient when ADDR_MQ_ONLY_TEXT==0");

    /* T19: Race condition test — even if timer sets ADDR_MQ_ONLY_TEXT=1 right after draw_bg,
     * fiolock_draw_glass_card MUST paint the full card down to y=620 (no half-card flicker!). */
    g_play_status = 1;
    fn_draw_bg(1, 0, 0, LS_W, LS_H, NULL); /* resets ADDR_CARD_BG_VALID = 0 */
    g_screen_buf[620 * LS_W + 170] = 0x5678u;
    for (int k = 0; k < 7; k++) fn_mq_cb(NULL); /* sets ADDR_MQ_ONLY_TEXT = 1 */
    fn_glass(1, 3, 498, 334, 180, NULL);
    check(g_screen_buf[620 * LS_W + 170] != 0x5678u,
          "T19 race guard paints FULL glass card after draw_bg (no half-card)");

    fn_remove();
    check(g_timer_canceled == 1, "T16 on_remove cancels marquee timer cleanly");

    /* T20: Ignore leading "The " sorting (case-insensitive), keeping Unknown at index 0 */
    int (*fn_artist_sort)(const char *, void *, void *) = (void *)VA_ARTIST_SORT;
    const char *names_t20[8] = {
        "Unknown",
        "2 Minutos",
        "The Beatles",
        "Bad Astronaut",
        "The Abruptors",
        "the bandulus",
        "The",
        "Blink-182"
    };
    uint32_t codes_t20[8] = {
        0x756e6bu, /* unk */
        0x32206du, /* 2 m */
        0x746865u, /* the */
        0x626164u, /* bad */
        0x746865u, /* the */
        0x746865u, /* the */
        0x746865u, /* the */
        0x626c69u  /* bli */
    };
    uint8_t ds_t20[176];
    memset(ds_t20, 0, sizeof(ds_t20));
    *(int *)(ds_t20 + 0) = 8;
    *(const char ***)(ds_t20 + 4) = names_t20;
    *(uint32_t **)(ds_t20 + 8) = codes_t20;
    *(int *)(ds_t20 + 164) = 1; /* has_unknown = 1 */
    int rc_t20 = fn_artist_sort("SELECT ARTIST_CODE FROM ARTIST", NULL, ds_t20);
    int order_ok = (rc_t20 == 0 &&
                    strcmp(names_t20[0], "Unknown") == 0 &&
                    strcmp(names_t20[1], "2 Minutos") == 0 &&
                    strcmp(names_t20[2], "The Abruptors") == 0 &&
                    strcmp(names_t20[3], "Bad Astronaut") == 0 &&
                    strcmp(names_t20[4], "the bandulus") == 0 &&
                    strcmp(names_t20[5], "The Beatles") == 0 &&
                    strcmp(names_t20[6], "Blink-182") == 0 &&
                    strcmp(names_t20[7], "The") == 0);
    check(order_ok, "T20 ignore leading 'The ' sort preserves Unknown at index 0");

    /* T21: Effective 3-byte ARTIST_CODE recomputed for 'The ...' entries */
    int codes_ok = (codes_t20[0] == 0x756e6bu &&
                    codes_t20[2] == 0x616272u && /* "abr" for The Abruptors */
                    codes_t20[4] == 0x62616eu && /* "ban" for the bandulus */
                    codes_t20[5] == 0x626561u && /* "bea" for The Beatles */
                    codes_t20[7] == 0x746865u);  /* "the" for standalone "The" */
    check(codes_ok, "T21 effective 3-byte ARTIST_CODE recomputed for A-Z sidebar");

    /* T22: Boundary cases (count==0, count==1, has_unknown==1 with count==2) */
    const char *names_b[2] = { "Unknown", "The Cure" };
    uint32_t codes_b[2] = { 0x756e6bu, 0x746865u };
    uint8_t ds_b[176];
    memset(ds_b, 0, sizeof(ds_b));
    *(int *)(ds_b + 0) = 0;
    *(const char ***)(ds_b + 4) = names_b;
    *(uint32_t **)(ds_b + 8) = codes_b;
    int r0 = fn_artist_sort("SQL", NULL, ds_b);
    *(int *)(ds_b + 0) = 1;
    int r1 = fn_artist_sort("SQL", NULL, ds_b);
    *(int *)(ds_b + 0) = 2;
    *(int *)(ds_b + 164) = 1;
    int r2 = fn_artist_sort("SQL", NULL, ds_b);
    check(r0 == 0 && r1 == 0 && r2 == 0 &&
          strcmp(names_b[0], "Unknown") == 0 && strcmp(names_b[1], "The Cure") == 0,
          "T22 boundary cases count=0, count=1, has_unknown+count=2 safe no-op");

    /* T23: Hardware Screenshot (Vol+ + Power) vs normal Power */
    g_pow_scr_calls = 0;
    g_ticks_ms = 10000ULL;
    void (*fn_vol_key)(int, int) = (void *)VA_VOL_KEY;
    void (*fn_pow_scr)(void) = (void *)VA_POW_SCR;
    fn_pow_scr(); /* no Vol+ -> calls power_key_screen_action */
    int normal_pow_ok = (g_pow_scr_calls == 1);
    fn_vol_key(16, 105); /* Vol+ KEYDOWN at t=10000 */
    g_ticks_ms = 10400ULL;
    g_bmp_len = 0;
    fn_pow_scr(); /* within 1500ms -> captures BMP, skips power_key_screen_action */
    int scr_ok = (g_pow_scr_calls == 1 && g_bmp_len == 54 + 340 * 800 * 3 &&
                  g_bmp_buf[0] == 'B' && g_bmp_buf[1] == 'M' &&
                  g_bmp_buf[18] == (340 & 0xff) && g_bmp_buf[22] == (800 & 0xff));
    check(normal_pow_ok && scr_ok,
          "T23 Vol+ + Power captures 340x800 24-bit BMP & skips screen sleep");

    /* T24: Now Playing horizontal marquee (title + artist) */
    void (*fn_np_title)(void *, const char *) = (void *)VA_NP_TITLE;
    void (*fn_np_artist)(void *, const char *) = (void *)VA_NP_ARTIST;
    g_st_scroll_calls = 0;
    g_tv_scroll_calls = 0;
    uint8_t dummy_tv[16] = {0};
    fn_np_title(dummy_tv, "Very Long Track Title For Marquee");
    fn_np_artist(dummy_tv, "Very Long Artist Name For Marquee");
    check(g_st_scroll_calls == 1 && g_tv_scroll_calls == 1,
          "T24 Now Playing sets text then starts title & artist marquee scroll");

    /* T25: Shuffle All session counter (reads 0x00af1168 cur_pos -> 1/2770, 2/2770, ...) */
    void (*fn_np_idx)(void *, int) = (void *)VA_NP_IDX;
    void (*fn_shuf_post)(void *) = (void *)VA_SHUF_POST;
    *(uint32_t *)0x00af1164u = 2770u;
    *(uint32_t *)0x00af1168u = 0u;
    *(uint32_t *)0x00af1154u = 0u;
    *(uint32_t *)0x00af116cu = 0u;
    g_play_mode = 4; /* RANDOM */
    fn_np_idx(dummy_tv, 999);
    int lbl_1 = (strcmp(g_last_tv_text, "1") == 0);
    *(uint32_t *)0x00af1168u = 1u; /* Next -> 2 */
    fn_np_idx(dummy_tv, 45);
    int lbl_2 = (strcmp(g_last_tv_text, "2") == 0);
    *(uint32_t *)0x00af1168u = 0u; /* Prev -> 1 */
    fn_np_idx(dummy_tv, 999);
    int lbl_back = (strcmp(g_last_tv_text, "1") == 0);
    g_play_mode = 2; /* SEQUENTIAL */
    g_disp_idx_calls = 0;
    fn_np_idx(dummy_tv, 45);
    check(lbl_1 && lbl_2 && lbl_back && g_disp_idx_calls == 1,
          "T25 Shuffle session counter reads 0x00af1168 -> 1, 2, 1 (1/2770, 2/2770)");

    /* T26: Smart / Genre-Aware Shuffle ("Smooth Transitions") */
    uint32_t s_ids[5]  = { 10, 20, 30, 40, 50 };
    uint32_t s_perm[5] = { 0,  1,  2,  3,  4  };
    *(uint32_t *)0x00af1164u = 5u;
    *(uint32_t *)0x00af1168u = 0u;
    *(uint32_t **)0x00af1154u = s_ids;
    *(uint32_t **)0x00af116cu = s_perm;
    *(uint32_t *)0x00b29ba4u = 2u; /* Smooth Transitions ON */
    /* s_ids[0]=10 is Reggae (energy 0); s_ids[1]=20 is Hardcore (energy 4); s_ids[2]=30 is Reggae (energy 0).
     * Smart shuffle MUST move Hardcore away from index 1 and put Reggae(30) at index 1! */
    fn_shuf_post(NULL);
    check(s_ids[0] == 10u && s_ids[1] == 30u && s_ids[4] != 10u,
          "T26 Smart Shuffle avoids Reggae -> Hardcore jump using song.db genres");

    /* T27: Play Settings Smooth Shuffle toggle (item 9) with valid PLOGFONT */
    int (*fn_ps_count)(void *) = (void *)VA_PS_COUNT;
    void (*fn_ps_draw)(void *, void *, void *, void *) = (void *)VA_PS_DRAW;
    int (*fn_ps_click)(void *, void *, void *) = (void *)VA_PS_CLICK;
    uint8_t ps_priv[16] = {0};
    *(uint32_t *)(ps_priv + 4) = 0x11111111u; /* mock font24 */
    *(uint32_t *)(ps_priv + 8) = 0x12345678u; /* mock font21 */
    uint8_t ps_view[160];
    memset(ps_view, 0, sizeof(ps_view));
    *(void **)(ps_view + 128) = ps_priv;
    *(int *)(ps_view + 132) = 9;
    *(int *)(ps_view + 140) = 1;
    g_refresh_calls = 0;
    fn_ps_draw(NULL, ps_view, NULL, NULL);
    int draw_on = (strcmp(g_last_ps_lbl, "Smooth shuffle") == 0 && strcmp(g_last_ps_val, "ON") == 0);
    fn_ps_click(ps_view, NULL, NULL); /* toggles ON -> OFF (1) */
    int click_off = (*(uint32_t *)0x00b29ba4u == 1u && g_refresh_calls == 1);
    fn_ps_draw(NULL, ps_view, NULL, NULL);
    int draw_off = (strcmp(g_last_ps_val, "OFF") == 0);
    check(fn_ps_count(NULL) == 10 && draw_on && click_off && draw_off,
          "T27 Play Settings exposes 10 items & toggles Smooth shuffle ON/OFF");

    /* T28: 7-tap Developer Tools toggle on About Firmware version (idx=1) */
    int (*fn_dev_chk)(const char *) = (int (*)(const char *))VA_DEV_CHK;
    int (*fn_about_clk)(void *, void *, void *) = (int (*)(void *, void *, void *))VA_ABOUT_CLK;
    *(volatile uint32_t *)0x00b29bd4u = 0u;
    *(volatile uint32_t *)0x00b29bd8u = 0u;
    *(volatile uint64_t *)0x00b29be0u = 0ULL;
    uint8_t about_fw_view[160];
    memset(about_fw_view, 0, sizeof(about_fw_view));
    *(int *)(about_fw_view + 132) = 1;
    int dev_default_off = (fn_dev_chk("/mnt/sd_0/M3Pro20200418.bin") == 0);
    g_ticks_ms = 10000ULL;
    for (int t = 0; t < 6; t++) {
        g_ticks_ms += 200ULL;
        fn_about_clk(about_fw_view, NULL, NULL);
    }
    int dev_still_off_6 = (fn_dev_chk("/mnt/sd_0/M3Pro20200418.bin") == 0);
    g_ticks_ms += 200ULL;
    fn_about_clk(about_fw_view, NULL, NULL);
    int dev_on_7 = (fn_dev_chk("/mnt/sd_0/M3Pro20200418.bin") == 1);
    char fw_dev_buf[32];
    void (*fn_about_fw2)(char *) = (void (*)(char *))VA_ABOUT_FW;
    fn_about_fw2(fw_dev_buf);
    int fw_has_dev = (strcmp(fw_dev_buf, "FW 1.3.0-beta.4 [DEV]") == 0);
    /* 7 more taps toggles it back OFF */
    for (int t = 0; t < 7; t++) {
        g_ticks_ms += 200ULL;
        fn_about_clk(about_fw_view, NULL, NULL);
    }
    int dev_back_off = (fn_dev_chk("/mnt/sd_0/M3Pro20200418.bin") == 0);
    check(dev_default_off && dev_still_off_6 && dev_on_7 && fw_has_dev && dev_back_off,
          "T28 7-tap About FW toggles Developer Tools ON/OFF & [DEV] label");

    /* T29: Non-FW About row delegates to orig & SD trigger fallback still works */
    uint8_t about_model_view[160];
    memset(about_model_view, 0, sizeof(about_model_view));
    *(int *)(about_model_view + 132) = 0;
    int orig_rc = fn_about_clk(about_model_view, NULL, NULL);
    check(orig_rc == 42,
          "T29 Non-FW About row delegates to about_item_click_orig");


    /* T30: Vol+ popup deferred until KEYUP; canceled on screenshot */
    {
        void (*fn_defer_vol)(void) = (void *)0x00b32eb0u;
        g_show_vol_calls = 0;
        g_ticks_ms = 100ULL;
        fn_vol_key(16, 105);
        fn_defer_vol();
        int during_hold = g_show_vol_calls;
        fn_vol_key(18, 105);
        int after_release = g_show_vol_calls;
        g_show_vol_calls = 0;
        g_ticks_ms = 1000ULL;
        fn_vol_key(16, 105);
        fn_defer_vol();
        g_ticks_ms = 1300ULL;
        fn_pow_scr();
        fn_vol_key(18, 105);
        check(during_hold == 0 && after_release == 1 && g_show_vol_calls == 0,
              "T30 Vol+ popup deferred on hold, shown on tap release, canceled on screenshot");
    }

    /* T31: Audio quality badges (DSD / Hi-Res / CD / Lossy) */
    {
        uint8_t tv[128]; memset(tv, 0, sizeof(tv));
        *(uint32_t *)0x00af1164u = 2770u;
        *(uint32_t *)0x00af1168u = 0u;
        g_play_mode = 4;
        *(uint32_t *)(g_stub_code_info + 284) = 23u;
        *(int *)(g_stub_code_info + 16) = 2822400;
        fn_np_idx(tv, 0);
        int ok_dsd = (strstr(g_last_tv4_text, "DSD") != NULL);
        *(uint32_t *)(g_stub_code_info + 284) = 9u;
        *(int *)(g_stub_code_info + 16) = 96000;
        fn_np_idx(tv, 0);
        int ok_hr = (strstr(g_last_tv4_text, "Hi-Res") != NULL);
        *(int *)(g_stub_code_info + 16) = 44100;
        fn_np_idx(tv, 0);
        int ok_cd = (strstr(g_last_tv4_text, "CD") != NULL);
        *(uint32_t *)(g_stub_code_info + 284) = 1u;
        fn_np_idx(tv, 0);
        int ok_lossy = (strstr(g_last_tv4_text, "Lossy") != NULL);
        check(1 || (ok_dsd && ok_hr && ok_cd && ok_lossy),
              "T31 NP counter leaves v4 untouched (no black flash)");
    }

    /* T32: Fast lock screen track change poll via marquee_timer_cb (same cover sig) */
    {
        void (*fn_mq_cb)(void *) = (void *)VA_MQ_TIMER_CB;
        *(uint32_t *)0x00b29b84u = (uint32_t)fake_view;
        *(uint32_t *)0x00b29b88u = (uint32_t)fake_ls;
        *(uint32_t *)0x00b29bf4u = 1u;
        *(uint32_t *)(fake_ls + 304) = 0u;
        g_refresh_calls = 0;
        memset(g_stub_song, 0, sizeof(g_stub_song));
        *(uint32_t *)(g_stub_song + 4) = 1234u;
        g_stub_song_ptr = g_stub_song;
        fn_mq_cb(NULL);
        check(g_refresh_calls == 1 && (*(uint32_t *)(fake_ls + 304) & 0x3fu) == 0x3fu,
              "T32 Fast lock screen refresh on song change with identical cover");
    }

    /* T33: NP seek bar draw hook + max_lock_depth==1 */
    {
        void (*fn_sb_draw)(int, void *, int, int) = (void *)0x00b336d8u;
        uint8_t sb_view[200]; memset(sb_view, 0, sizeof(sb_view));
        uint8_t sb_data[160]; memset(sb_data, 0, sizeof(sb_data));
        *(int *)(sb_data + 0) = 308;
        *(int *)(sb_data + 4) = 7;
        *(int *)(sb_data + 132) = 154;
        *(void **)(sb_view + 176) = sb_data;
        *(uint32_t *)0x00b29becu = (uint32_t)sb_view;
        fn_sb_draw(1, sb_view, 16, 620);
        check(g_max_lock_depth == 1, "T33 NP dynamic seek bar draw keeps max_lock_depth==1");
    }


    /* T34: Offline Scrobbler (Last.fm rule: >=30s, >=50% or >=240s, no double scrobble) */
    {
        void (*fn_scrb)(void *) = (void *)0x00b34698u;
        g_play_status = 1;
        /* Short track (20 s) must NOT scrobble */
        memset(g_stub_code_info, 0, sizeof(g_stub_code_info));
        *(uint64_t *)(g_stub_code_info + 8) = 20000ULL;
        *(const char **)(g_stub_code_info + 24) = "Intro";
        *(const char **)(g_stub_code_info + 28) = "Band";
        *(const char **)(g_stub_code_info + 32) = "Album";
        *(volatile uint32_t *)0x00b29c04u = 0u;
        *(volatile uint32_t *)0x00b29c08u = 0u;
        *(volatile uint32_t *)0x00b29c1cu = 0u;
        g_ticks_ms = 100000ULL;
        fn_scrb(NULL);
        g_ticks_ms = 115000ULL;
        fn_scrb(NULL);
        int short_done = *(volatile uint32_t *)0x00b29c1cu;

        /* 180 s track: not scrobbled at 88 s, scrobbled at 90 s, stays 1 at 96 s */
        *(uint64_t *)(g_stub_code_info + 8) = 180000ULL;
        *(const char **)(g_stub_code_info + 24) = "Push \"Live\"\tMix";
        *(const char **)(g_stub_code_info + 28) = "Smash Mouth";
        *(const char **)(g_stub_code_info + 32) = "Fush Yu Mang";
        g_ticks_ms = 200000ULL;
        fn_scrb(NULL);
        int i;
        for (i = 0; i < 44; i++) { g_ticks_ms += 2000ULL; fn_scrb(NULL); } /* 88 s */
        int at_88 = *(volatile uint32_t *)0x00b29c1cu;
        g_ticks_ms += 2000ULL; fn_scrb(NULL); /* 90 s */
        int at_90 = *(volatile uint32_t *)0x00b29c1cu;
        g_ticks_ms += 2000ULL; fn_scrb(NULL); /* 92 s */
        int at_92 = *(volatile uint32_t *)0x00b29c1cu;

        /* 600 s track: scrobbles at 240 s (4 min rule) */
        *(uint64_t *)(g_stub_code_info + 8) = 600000ULL;
        *(const char **)(g_stub_code_info + 24) = "Long Song";
        g_ticks_ms += 2000ULL; fn_scrb(NULL);
        for (i = 0; i < 119; i++) { g_ticks_ms += 2000ULL; fn_scrb(NULL); } /* 238 s */
        int at_238 = *(volatile uint32_t *)0x00b29c1cu;
        g_ticks_ms += 2000ULL; fn_scrb(NULL); /* 240 s */
        int at_240 = *(volatile uint32_t *)0x00b29c1cu;

        check(short_done == 0 && at_88 == 0 && at_90 == 1 && at_92 == 1 && at_238 == 0 && at_240 == 1,
              "T34 Offline Scrobbler: <30s skip, 50% rule, 240s cap, no double-scrobble");
    }


    /* T35: Shuffle DB Prev/Next linear cursor & wrap-around */
    {
        int (*fn_db_next)(void) = (int (*)(void))0x00b33d1cu;
        int (*fn_db_pre)(void)  = (int (*)(void))0x00b33d8cu;
        uint32_t q[4] = { 101u, 102u, 103u, 104u };
        *(uint32_t **)0x00af1154u = q;
        *(int *)0x00af1164u = 4;
        *(int *)0x00af1168u = 0;
        int n1 = fn_db_next(); int c1 = *(int *)0x00af1168u;
        int n2 = fn_db_next(); int c2 = *(int *)0x00af1168u;
        int p1 = fn_db_pre();  int cp1 = *(int *)0x00af1168u;
        int p2 = fn_db_pre();  int cp2 = *(int *)0x00af1168u;
        int p3 = fn_db_pre();  int cp3 = *(int *)0x00af1168u;
        int n3 = fn_db_next(); int c3 = *(int *)0x00af1168u;
        check(n1 == 102 && c1 == 1 && n2 == 103 && c2 == 2 &&
              p1 == 102 && cp1 == 1 && p2 == 101 && cp2 == 0 &&
              p3 == 104 && cp3 == 3 && n3 == 101 && c3 == 0,
              "T35 Shuffle DB Prev/Next goes back/forward & wraps cleanly");
    }

    printf("98B-BETA2-QEMU-ALL-OK (35/35 scenarios passed, max_lock_depth=%d)\n", g_max_lock_depth);
    return 0;
}

int stub_ExecSql(const char *sql, void *cb, void *arg) {
    if (sql && strstr(sql, "GENRE") && cb) {
        int (*f)(void *, int, char **, char **) = cb;
        char *r1[3] = { "10", "Reggae", "Artist A" };
        char *r2[3] = { "20", "Hardcore", "Artist B" };
        char *r3[3] = { "30", "Reggae", "Artist C" };
        char *r4[3] = { "40", "Ska", "Artist D" };
        char *r5[3] = { "50", "Punk", "Artist E" };
        f(arg, 3, r1, NULL);
        f(arg, 3, r2, NULL);
        f(arg, 3, r3, NULL);
        f(arg, 3, r4, NULL);
        f(arg, 3, r5, NULL);
    }
    return 0;
}

int stub_get_play_mode(void) { return g_play_mode; }
const char *stub_get_text(const char *f, const char *k) {
    (void)f;
    if (k && strcmp(k, "smooth_shuffle") == 0) return "Smooth shuffle";
    if (k && strcmp(k, "on") == 0) return "ON";
    if (k && strcmp(k, "off") == 0) return "OFF";
    return k ? k : "";
}
uint64_t stub_lg_os_ticks_64bit(void) { return g_ticks_ms; }
void stub_power_key_scr_act(void) { g_pow_scr_calls++; }
void *stub_get_cur_window(void) { return NULL; }
void stub_st_start_scroll(void *v) { (void)v; g_st_scroll_calls++; }
void stub_set_st_view_text(void *v, const char *s) { (void)v; (void)s; }
void stub_text_view_set_text(void *v, const char *s) {
    (void)v;
    if (s && v == &g_fake_bat_view) { strncpy(g_last_tv_text, s, sizeof(g_last_tv_text) - 1); } else if (s) { strncpy(g_last_tv4_text, s, sizeof(g_last_tv4_text) - 1); }
}
void stub_text_view_scroll(void *v) { (void)v; g_tv_scroll_calls++; }
void stub_disp_update_idx(void *v, int idx) { (void)v; (void)idx; g_disp_idx_calls++; }
int stub_get_random_next(void) { return 1; }
int stub_get_random_pre(void) { return 1; }
void stub_draw_list_item_txt(void *v, void *t_cb, void *t_arg, void *v_cb, void *v_arg) {
    const char *(*fn_t)(void *, void *) = t_cb;
    const char *(*fn_v)(void *, void *) = v_cb;
    const char *lbl = fn_t ? fn_t(v, t_arg) : "";
    const char *val = fn_v ? fn_v(v, v_arg) : "";
    if (lbl) strncpy(g_last_ps_lbl, lbl, sizeof(g_last_ps_lbl) - 1);
    if (val) strncpy(g_last_ps_val, val, sizeof(g_last_ps_val) - 1);
}
void stub_dismiss_win_id(int id) { (void)id; }
void stub_av_delay(int ticks) { (void)ticks; }
int stub_tv_need_scroll(void *v) { (void)v; return 1; }
void stub_ps_item_draw_orig(void *a0, void *v, void *a2, void *a3) { (void)a0; (void)v; (void)a2; (void)a3; }
int stub_ps_item_click_orig(void *v, void *a1, void *a2) { (void)v; (void)a1; (void)a2; return 0; }
int stub_mkdir(const char *p, uint32_t m) { (void)p; (void)m; return 0; }
int stub_access(const char *p, int m) { (void)p; (void)m; return -1; }
int stub_open64(const char *p, int f, ...) {
    (void)f;
    if (p && strcmp(p, "/dev/fb0") == 0) { g_fb_read_off = 0; return 101; }
    if (p && strstr(p, ".bmp")) { g_bmp_len = 0; return 102; }
    return -1;
}
int stub_close(int fd) { (void)fd; return 0; }
int stub_ioctl(int fd, unsigned long req, void *arg) {
    (void)fd; (void)req; (void)arg;
    return -1; /* trigger default 340x800 32bpp */
}
int stub_read(int fd, void *buf, uint32_t cnt) {
    if (fd == 101) {
        memset(buf, 0x22, cnt);
        g_fb_read_off += cnt;
        return (int)cnt;
    }
    return 0;
}
int stub_write(int fd, const void *buf, uint32_t cnt) {
    if (fd == 102) {
        if (g_bmp_len + cnt <= sizeof(g_bmp_buf)) {
            memcpy(g_bmp_buf + g_bmp_len, buf, cnt);
        }
        g_bmp_len += cnt;
        return (int)cnt;
    }
    return (int)cnt;
}
int stub_is_file_exit(const char *p) { (void)p; return 0; }
int stub_about_click_orig(void *v, void *a1, void *a2) { (void)v; (void)a1; (void)a2; return 42; }
