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
#define VA_ERASE_PART    0x00b30e94u
#define VA_ERASE_CARD    0x00b31148u
#define VA_GLASS_CARD    0x00b311a0u
#define VA_CREATE        0x00b31dd8u
#define VA_REMOVE        0x00b31f18u
#define VA_MQ_TIMER_CB   0x00b32278u
#define VA_FMT_DATE      0x00b324bcu
#define VA_CLOCK_RECT    0x00b3260cu
#define VA_DATE_TEXT     0x00b32694u
#define VA_BAT_VIEW      0x00b32758u
#define VA_LAYOUT_BAT    0x00b327e0u
#define VA_MQ_TITLE      0x00b328b0u
#define VA_MQ_ARTIST     0x00b328fcu
#define VA_ABOUT_MODEL   0x00b32948u
#define VA_ABOUT_FW      0x00b329a8u
#define VA_SHUF_NAME     0x00b32a1cu
#define VA_SHUF_CLICK    0x00b32a78u
#define VA_ARTIST_SORT   0x00b32ba0u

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
static MG_RECT g_fake_bat_view;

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
    return (id == 1) ? &g_fake_bat_view : NULL;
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

int main(void) {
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
    check(strcmp(s1, "Encore M3Pro") == 0 && strcmp(s2, "FW 1.2.0-beta.1") == 0,
          "T11 About branding Encore M3Pro / FW 1.2.0-beta.1");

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

    printf("95-BETA1-QEMU-ALL-OK (22/22 scenarios passed, max_lock_depth=%d)\n", g_max_lock_depth);
    return 0;
}

int stub_ExecSql(const char *sql, void *cb, void *arg) {
    (void)sql; (void)cb; (void)arg;
    return 0;
}
