/*
 * 85_encore_mod.c — Encore M3Pro v1.1.2-alpha.3 (Round 85 polish)
 *
 * Retains all verified Round 81-84 fixes & features:
 *   - Linux 3.10.14 set_brk/.bss fix (all PT_LOAD filesz == memsz)
 *   - ZERO nested LockDC() calls (strict __mg_gdilock safety, max_lock_depth=1)
 *   - Apple Music-style dynamic 4-corner gradient + 252x252 rounded cover art
 *   - No black placeholder square when no cover / no music
 *   - All 8 draw_dial0 erase calls routed through fiolock_erase_part (no starry bars)
 *   - dirty |= 0x3f + unlock threshold y=685
 *   - Clean 3x2 Home menu with direct Shuffle All button (red icon)
 *   - About screen branding: "Encore M3Pro" / "FW 1.1.2-alpha.3"
 *
 * New in Round 85:
 *   1. Center clock, date, and battery vertically on the lock screen when
 *      nothing is playing (get_play_status() < 0 || == 3 || == 8).
 *   2. Omit "AM"/"PM" (and Chinese equivalents) from the lock screen date line
 *      when in 24-hour mode (get_time_mode() != 1); draw_dial0 automatically
 *      re-centers the shortened string horizontally on 340 px.
 *   3. Translucent frosted glass playback controls card (fiolock_draw_glass_card)
 *      blended directly over the cached gradient with a subtle 1 px rim light.
 *   4. Combined with patcher removing Calculator/E-book from swipe-down quick
 *      menu (centering Recorder) and disabling Calculator/E-book/Gallery entry
 *      windows globally.
 *
 * Freestanding MIPS32r2 / O32, pure 32-bit integer math, zero floats,
 * zero malloc (except fiohome_shuffle_all_onclick), zero GOT/.data/.bss/relocs.
 * Placed in PT_LOAD RX @ VA 0x00b30000..0x00b40000 (64 KB).
 */

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef int HDC;

typedef struct {
    int left;
    int top;
    int right;
    int bottom;
} MG_RECT;

#define ADDR_LAST_COV_SIG       0x00b29b00u
#define ADDR_CACHED_PAL         0x00b29b04u  /* 4 * 3 ints = 48 B (0x00b29b04..0x00b29b34) */
#define ADDR_LAST_IDLE          0x00b29b38u  /* 4 B cached idle state */
#define ADDR_SHUFFLE_LABEL      0x00b29b40u  /* 16 B RW scratch inside extended LOAD[1] */
#define ADDR_MUSIC_LABEL        0x00b29b50u  /* 16 B RW scratch for "Music" */
#define ADDR_MARQUEE_STATE      0x00b29b60u  /* 2 slots * 4 ints = 32 B (active, px, pause, tw) */
#define ADDR_MQ_TIMER           0x00b29b80u  /* timer_service handle */
#define ADDR_LS_VIEW_PTR        0x00b29b84u  /* current lock screen view ptr */
#define ADDR_LS_DATA_PTR        0x00b29b88u  /* current lock screen data ptr */
#define ADDR_MQ_ONLY_TEXT       0x00b29b8cu  /* 1 = repaint text band only (preserve buttons!) */
#define ADDR_CARD_BG_VALID      0x00b29b90u  /* 1 = full glass card is currently drawn on mem_dc */
#define MQ_TEXT_BAND_BOTTOM     578          /* title 511..541, artist 546..576; buttons start below */
#define SENTINEL_FORCE_REDRAW   0xdeadbeefu

#define MARQUEE_CLIP_L          16
#define MARQUEE_CLIP_R          324
#define MARQUEE_MAX_W           (MARQUEE_CLIP_R - MARQUEE_CLIP_L) /* 308 px */
#define MARQUEE_GAP             48
#define MARQUEE_STEP_PX         4
#define MARQUEE_INIT_PAUSE      6
#define MARQUEE_TIMER_MS        120

#define LS_W                    340
#define LS_H                    800

/* Album art card geometry (centered between battery y=162..195 and card y=498..) */
#define ART_SZ                  252
#define ART_X                   44          /* (340 - 252) / 2 */
#define ART_Y                   218
#define ART_R                   16
#define ART_SHADOW_DY           6
#define ART_SHADOW_DX           0
#define STRIP_ROWS              4

/* Lock screen idle vertical centering offset (shifts [42..195] -> [292..445]) */
#define IDLE_SHIFT_Y            250
#define BAT_BASE_Y              162

/* Frosted glass controls card corner radius */
#define GLASS_R                 20

extern int   get_cover_using_type(void);
extern HDC   get_playing_cover_hdc(void);
extern void  share_info_get_size(int *w, int *h);
extern u8   *LockDC(HDC hdc, const MG_RECT *prc, int *w, int *h, int *pitch);
extern void  UnlockDC(HDC hdc);
extern void  FillBoxWithBitmap(HDC hdc, int x, int y, int w, int h, const void *bmp);
extern void  FillBitmapPartInBox(HDC hdc, int xo, int yo, int w, int h, int bw, int bh, const void *bmp, int sx, int sy);
extern void *get_playing_song(void);
extern void *fiolock_get_battery_view(void *root, int id);
#define ADDR_LAST_SONG_KEY      0x00b29bf0u
#define ADDR_MQ_POLL_CNT        0x00b29bf4u
static void fioscrb_ensure_timer(void);
extern void  init_theme_lock_screen(void);
extern void  set_watcher_wait_for_cover(void);
extern void  remove_watcher_wait_for_cover(void);
extern void  toolbar_show(void);
extern int   get_pedometer_service_status(void);
extern void  refresh_screen(void);

extern int   get_time_mode(void);
extern int   get_play_status(void);
extern int   sprintf(char *str, const char *fmt, ...);
extern void  SetRect(MG_RECT *prc, int left, int top, int right, int bottom);
extern int   DrawTextEx2(HDC hdc, const char *text, int len, MG_RECT *prc, int indent, u32 format, void *font);
extern void *search_view_group_by_id(void *root, int id);
extern int   caculate_text_size(HDC hdc, const char *text, MG_RECT *rc, u32 format);
extern int   SelectClipRect(HDC hdc, const MG_RECT *prc);
extern void *create_timer_service(int ms, int flag, void *ctx, void (*cb)(void *));
extern void  set_exec_count(void *ts, int count);
extern void  start_new_job(void *ts);
extern void  cancel_timing(void *ts);

extern int   count_song_from_song_table(int arg0);
extern void  query_ids_from_song_table(int arg0, void *ids_8b_stride);
extern void *malloc(u32 size);
extern void  free(void *ptr);
extern void  sqlite3_randomness(int n, void *buf);
extern void *find_win_by_id(int id);
extern void  window_block_msg(void *win, int block);
extern void  set_play_mode(int mode);
extern int   play_through_db(int song_id, int cate_name, int cate_val, int artist_name, int artist_val, int is_like);
extern void  show_new_playing_win(void);

#define PLAY_MODE_RANDOM        4
#define HOME_WIN_ID             2

typedef struct {
    int r, g, b;
} RGB;

static inline u32 div_u32(u32 a, u32 b)
{
    u32 q;
    __asm__ volatile(
        "divu $zero, %1, %2\n\t"
        "mflo %0"
        : "=r"(q)
        : "r"(a), "r"(b)
        : "hi", "lo"
    );
    return q;
}

static inline int div_s32(int a, int b)
{
    int q;
    __asm__ volatile(
        "div $zero, %1, %2\n\t"
        "mflo %0"
        : "=r"(q)
        : "r"(a), "r"(b)
        : "hi", "lo"
    );
    return q;
}

static inline u32 rem_u32(u32 a, u32 b)
{
    u32 r;
    __asm__ volatile(
        "divu $zero, %1, %2\n\t"
        "mfhi %0"
        : "=r"(r)
        : "r"(a), "r"(b)
        : "hi", "lo"
    );
    return r;
}

static inline int clamp255(int v)
{
    if (v < 0) return 0;
    if (v > 255) return 255;
    return v;
}

static inline u16 pack565(int r, int g, int b)
{
    return (u16)(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3));
}

static inline int fiolock_is_idle(void)
{
    int st = get_play_status();
    return (st < 0 || st == 3 || st == 8) ? 1 : 0;
}

static inline void load_cached_palette(RGB c[4])
{
    volatile int *pal = (volatile int *)ADDR_CACHED_PAL;
    if (pal[0] == 0 && pal[1] == 0 && pal[2] == 0 &&
        pal[9] == 0 && pal[10] == 0 && pal[11] == 0) {
        c[0].r = 46; c[0].g = 54; c[0].b = 72;
        c[1].r = 34; c[1].g = 40; c[1].b = 56;
        c[2].r = 22; c[2].g = 26; c[2].b = 36;
        c[3].r = 14; c[3].g = 17; c[3].b = 24;
    } else {
        int i;
        for (i = 0; i < 4; i++) {
            c[i].r = pal[i * 3 + 0];
            c[i].g = pal[i * 3 + 1];
            c[i].b = pal[i * 3 + 2];
        }
    }
}

static inline RGB read_px(const u8 *base, int pitch, int bpp, int x, int y)
{
    RGB c;
    const u8 *row = base + y * pitch;
    if (bpp == 2) {
        u32 p = *(const u16 *)(row + (x << 1));
        u32 r5 = (p >> 11) & 0x1fu;
        u32 g6 = (p >> 5)  & 0x3fu;
        u32 b5 = p         & 0x1fu;
        c.r = (int)((r5 << 3) | (r5 >> 2));
        c.g = (int)((g6 << 2) | (g6 >> 4));
        c.b = (int)((b5 << 3) | (b5 >> 2));
    } else {
        const u8 *px = row + (x << 2);
        c.b = px[0];
        c.g = px[1];
        c.r = px[2];
    }
    return c;
}

static inline void write_px(u8 *base, int pitch, int bpp, int x, int y, int r, int g, int b)
{
    u8 *row = base + y * pitch;
    if (bpp == 2) {
        *(u16 *)(row + (x << 1)) = pack565(r, g, b);
    } else {
        *(u32 *)(row + (x << 2)) = 0xff000000u | ((u32)r << 16) | ((u32)g << 8) | (u32)b;
    }
}

static inline int inside_round_rect_wh(int lx, int ly, int w, int h, int r)
{
    int dx = 0, dy = 0;
    if (lx < r) dx = (r - 1) - lx;
    else if (lx >= w - r) dx = lx - (w - r);
    if (ly < r) dy = (r - 1) - ly;
    else if (ly >= h - r) dy = ly - (h - r);
    if (dx == 0 || dy == 0) return 1;
    return (dx * dx + dy * dy) <= (r * r);
}

static inline int inside_round_rect(int lx, int ly, int sz, int r)
{
    return inside_round_rect_wh(lx, ly, sz, sz, r);
}

static void fill_gradient_rect(u8 *dst, int dpitch, int dbpp, const RGB c[4], int x0, int y0, int x1, int y1)
{
    int py, px;
    for (py = y0; py < y1; py++) {
        u32 ty = ((u32)py * 20972u) >> 16; /* py * 256 / 800 */
        ty = (ty * ty * (768u - 2u * ty)) >> 16;
        u32 iy = 256u - ty;

        int lr = (int)(((u32)c[0].r * iy + (u32)c[2].r * ty) >> 8);
        int lg = (int)(((u32)c[0].g * iy + (u32)c[2].g * ty) >> 8);
        int lb = (int)(((u32)c[0].b * iy + (u32)c[2].b * ty) >> 8);
        int rr = (int)(((u32)c[1].r * iy + (u32)c[3].r * ty) >> 8);
        int rg = (int)(((u32)c[1].g * iy + (u32)c[3].g * ty) >> 8);
        int rb = (int)(((u32)c[1].b * iy + (u32)c[3].b * ty) >> 8);

        u8 *row = dst + py * dpitch;
        int d0 = (py & 1) ? 3 : 0;
        int d1 = (py & 1) ? 1 : 2;

        if (dbpp == 2) {
            u16 *r16 = (u16 *)row;
            for (px = x0; px < x1; px++) {
                u32 tx = ((u32)px * 197379u) >> 18; /* px * 256 / 340 */
                u32 ix = 256u - tx;
                int d = (px & 1) ? d1 : d0;
                int dr = (d - 1) << 1;
                int dg = (d - 1);
                int r = clamp255((int)(((u32)lr * ix + (u32)rr * tx) >> 8) + dr);
                int g = clamp255((int)(((u32)lg * ix + (u32)rg * tx) >> 8) + dg);
                int b = clamp255((int)(((u32)lb * ix + (u32)rb * tx) >> 8) + dr);
                r16[px] = pack565(r, g, b);
            }
        } else {
            u32 *r32 = (u32 *)row;
            for (px = x0; px < x1; px++) {
                u32 tx = ((u32)px * 197379u) >> 18;
                u32 ix = 256u - tx;
                int r = clamp255((int)(((u32)lr * ix + (u32)rr * tx) >> 8));
                int g = clamp255((int)(((u32)lg * ix + (u32)rg * tx) >> 8));
                int b = clamp255((int)(((u32)lb * ix + (u32)rb * tx) >> 8));
                r32[px] = 0xff000000u | ((u32)r << 16) | ((u32)g << 8) | (u32)b;
            }
        }
    }
}

static void tone_color(RGB *c, int max_lum, int boost_pct, int min_lum)
{
    int r = c->r, g = c->g, b = c->b;
    int lum = (r * 77 + g * 150 + b * 29) >> 8;

    r = clamp255(lum + div_s32((r - lum) * boost_pct, 100));
    g = clamp255(lum + div_s32((g - lum) * boost_pct, 100));
    b = clamp255(lum + div_s32((b - lum) * boost_pct, 100));

    int lum2 = (r * 77 + g * 150 + b * 29) >> 8;
    if (lum2 > max_lum && lum2 > 0) {
        r = (int)div_u32((u32)(r * max_lum), (u32)lum2);
        g = (int)div_u32((u32)(g * max_lum), (u32)lum2);
        b = (int)div_u32((u32)(b * max_lum), (u32)lum2);
    } else if (lum2 < min_lum) {
        int d = min_lum - lum2;
        r = clamp255(r + d);
        g = clamp255(g + d);
        b = clamp255(b + d);
    }
    c->r = r;
    c->g = g;
    c->b = b;
}

static u32 compute_cover_sig(void)
{
    int ctype = get_cover_using_type();
    if (!ctype) return 0u;
    HDC chdc = get_playing_cover_hdc();
    if (chdc == 0 || chdc == -1) return 0u;

    int cw = 0, ch = 0;
    share_info_get_size(&cw, &ch);
    if (cw < 16 || ch < 16 || cw > 1024 || ch > 1024) return 0u;

    MG_RECT rc = { 0, 0, cw, ch };
    int lw = 0, lh = 0, lpitch = 0;
    u8 *px = LockDC(chdc, &rc, &lw, &lh, &lpitch);
    if (!px || lw < 16 || lh < 16 || lpitch < lw * 2) {
        if (px) UnlockDC(chdc);
        return 0u;
    }

    int bpp = (lpitch >= lw * 4) ? 4 : 2;
    u32 h = 2166136261u ^ (u32)chdc ^ ((u32)ctype << 16);
    int gy, gx;
    for (gy = 0; gy < 4; gy++) {
        int y = (((gy << 2) + 1) * lh + (lh >> 1)) >> 4;
        if (y >= lh) y = lh - 1;
        for (gx = 0; gx < 4; gx++) {
            int x = (((gx << 2) + 1) * lw + (lw >> 1)) >> 4;
            if (x >= lw) x = lw - 1;
            u32 sample = (bpp == 2)
                ? *(const u16 *)(px + y * lpitch + (x << 1))
                : *(const u32 *)(px + y * lpitch + (x << 2));
            h = (h ^ sample) * 16777619u;
        }
    }
    UnlockDC(chdc);
    if (h == 0u || h == SENTINEL_FORCE_REDRAW) h ^= 0x55aa55aau;
    return h;
}

static void draw_shadow(u8 *dst, int dpitch, int dbpp, int has_cover)
{
    int ly, lx;

    /* When no cover is available (or no music is playing), leave the clean gradient */
    if (!has_cover) return;

    for (ly = 0; ly < ART_SZ; ly++) {
        int dy = ART_Y + ART_SHADOW_DY + ly;
        if (dy < 0 || dy >= LS_H) continue;
        for (lx = 0; lx < ART_SZ; lx++) {
            int dx = ART_X + ART_SHADOW_DX + lx;
            if (dx < 0 || dx >= LS_W) continue;
            if (!inside_round_rect(lx, ly, ART_SZ, ART_R)) continue;
            RGB bg = read_px(dst, dpitch, dbpp, dx, dy);
            write_px(dst, dpitch, dbpp, dx, dy, (bg.r * 158) >> 8, (bg.g * 158) >> 8, (bg.b * 158) >> 8);
        }
    }
}

__attribute__((section(".text.fiolock_draw_bg")))
void fiolock_draw_bg(HDC mem_dc, int x, int y, int w, int h, const void *bmp)
{
    RGB c[4];
    c[0].r = 46; c[0].g = 54; c[0].b = 72;
    c[1].r = 34; c[1].g = 40; c[1].b = 56;
    c[2].r = 22; c[2].g = 26; c[2].b = 36;
    c[3].r = 14; c[3].g = 17; c[3].b = 24;

    u32 sig = 0u;
    int has_cover = 0;
    HDC chdc = 0;
    int cw = 0, ch = 0;

    /* PHASE 1: Lock cover DC ONLY, extract palette + signature, UNLOCK */
    int ctype = fiolock_is_idle() ? 0 : get_cover_using_type();
    if (ctype) {
        chdc = get_playing_cover_hdc();
        if (chdc != 0 && chdc != -1) {
            share_info_get_size(&cw, &ch);
            if (cw >= 16 && ch >= 16 && cw <= 1024 && ch <= 1024) {
                MG_RECT crc = { 0, 0, cw, ch };
                int lw = 0, lh = 0, lpitch = 0;
                u8 *src = LockDC(chdc, &crc, &lw, &lh, &lpitch);
                if (src && lw >= 16 && lh >= 16 && lpitch >= lw * 2) {
                    int sbpp = (lpitch >= lw * 4) ? 4 : 2;
                    u32 qr[4] = {0, 0, 0, 0};
                    u32 qg[4] = {0, 0, 0, 0};
                    u32 qb[4] = {0, 0, 0, 0};
                    u32 qw[4] = {0, 0, 0, 0};
                    u32 hash = 2166136261u ^ (u32)chdc ^ ((u32)ctype << 16);

                    int gy, gx;
                    for (gy = 0; gy < 16; gy++) {
                        int sy = (gy * lh + (lh >> 1)) >> 4;
                        if (sy >= lh) sy = lh - 1;
                        int qy = (gy < 8) ? 0 : 2;
                        for (gx = 0; gx < 16; gx++) {
                            int sx = (gx * lw + (lw >> 1)) >> 4;
                            if (sx >= lw) sx = lw - 1;
                            int q = qy + ((gx < 8) ? 0 : 1);

                            if ((gy & 3) == 1 && (gx & 3) == 1) {
                                u32 sample = (sbpp == 2)
                                    ? *(const u16 *)(src + sy * lpitch + (sx << 1))
                                    : *(const u32 *)(src + sy * lpitch + (sx << 2));
                                hash = (hash ^ sample) * 16777619u;
                            }

                            RGB p = read_px(src, lpitch, sbpp, sx, sy);
                            int mx = p.r; if (p.g > mx) mx = p.g; if (p.b > mx) mx = p.b;
                            int mn = p.r; if (p.g < mn) mn = p.g; if (p.b < mn) mn = p.b;
                            int sat = mx - mn;
                            int lum = (p.r * 77 + p.g * 150 + p.b * 29) >> 8;
                            u32 wt = (lum < 16 || lum > 238) ? 1u : (u32)(2 + (sat >> 1));

                            qr[q] += (u32)p.r * wt;
                            qg[q] += (u32)p.g * wt;
                            qb[q] += (u32)p.b * wt;
                            qw[q] += wt;
                        }
                    }

                    int q;
                    for (q = 0; q < 4; q++) {
                        if (qw[q] > 0) {
                            c[q].r = (int)div_u32(qr[q], qw[q]);
                            c[q].g = (int)div_u32(qg[q], qw[q]);
                            c[q].b = (int)div_u32(qb[q], qw[q]);
                        }
                    }
                    tone_color(&c[0], 92, 135, 28);
                    tone_color(&c[1], 84, 135, 24);
                    tone_color(&c[2], 58, 128, 18);
                    tone_color(&c[3], 44, 125, 14);

                    if (hash == 0u || hash == SENTINEL_FORCE_REDRAW) hash ^= 0x55aa55aau;
                    sig = hash;
                    has_cover = 1;
                }
                if (src) UnlockDC(chdc);
            }
        }
    }

    *(volatile u32 *)ADDR_LAST_COV_SIG = sig;
    {
        volatile int *pal = (volatile int *)ADDR_CACHED_PAL;
        int i;
        for (i = 0; i < 4; i++) {
            pal[i * 3 + 0] = c[i].r;
            pal[i * 3 + 1] = c[i].g;
            pal[i * 3 + 2] = c[i].b;
        }
    }

    /* PHASE 2: Lock destination DC ONLY, draw full gradient + shadow, UNLOCK */
    MG_RECT rc = { 0, 0, LS_W, LS_H };
    int dw = 0, dh = 0, dpitch = 0;
    u8 *dst = LockDC(mem_dc, &rc, &dw, &dh, &dpitch);
    if (!dst || dw < LS_W || dh < LS_H || dpitch < LS_W * 2) {
        if (dst) UnlockDC(mem_dc);
        FillBoxWithBitmap(mem_dc, x, y, w, h, bmp);
        return;
    }

    int dbpp = (dpitch >= dw * 4) ? 4 : 2;
    fill_gradient_rect(dst, dpitch, dbpp, c, 0, 0, LS_W, LS_H);
    *(volatile u32 *)ADDR_CARD_BG_VALID = 0u;
    draw_shadow(dst, dpitch, dbpp, has_cover);
    UnlockDC(mem_dc);

    if (!has_cover) return;

    /* PHASE 3: Copy 252x252 rounded album art in 4-row strips (ZERO nested LockDC!) */
    u32 strip[STRIP_ROWS * ART_SZ];
    MG_RECT crc = { 0, 0, cw, ch };
    MG_RECT drc = { 0, 0, LS_W, LS_H };
    int y0;
    for (y0 = 0; y0 < ART_SZ; y0 += STRIP_ROWS) {
        int rows = ART_SZ - y0;
        if (rows > STRIP_ROWS) rows = STRIP_ROWS;

        int lw = 0, lh = 0, lpitch = 0;
        u8 *src = LockDC(chdc, &crc, &lw, &lh, &lpitch);
        if (!src || lw < 16 || lh < 16 || lpitch < lw * 2) {
            if (src) UnlockDC(chdc);
            break;
        }
        int sbpp = (lpitch >= lw * 4) ? 4 : 2;
        int side = (lw < lh) ? lw : lh;
        int sx0 = (lw - side) >> 1;
        int sy0 = (lh - side) >> 1;
        u32 step = div_u32((u32)((side - 1) * 256), (u32)(ART_SZ - 1));

        int ry, lx;
        for (ry = 0; ry < rows; ry++) {
            int ly = y0 + ry;
            int fy = (int)((u32)ly * step);
            int sy = sy0 + (fy >> 8);
            int wy = fy & 0xff;
            int iwy = 256 - wy;
            if (sy >= lh) sy = lh - 1;
            int sy1 = (sy + 1 < lh) ? (sy + 1) : sy;
            u32 *out = strip + ry * ART_SZ;

            for (lx = 0; lx < ART_SZ; lx++) {
                int fx = (int)((u32)lx * step);
                int sx = sx0 + (fx >> 8);
                int wx = fx & 0xff;
                int iwx = 256 - wx;
                if (sx >= lw) sx = lw - 1;
                int sx1 = (sx + 1 < lw) ? (sx + 1) : sx;

                RGB p00 = read_px(src, lpitch, sbpp, sx, sy);
                RGB p10 = read_px(src, lpitch, sbpp, sx1, sy);
                RGB p01 = read_px(src, lpitch, sbpp, sx, sy1);
                RGB p11 = read_px(src, lpitch, sbpp, sx1, sy1);

                int tr = (p00.r * iwx + p10.r * wx) >> 8;
                int tg = (p00.g * iwx + p10.g * wx) >> 8;
                int tb = (p00.b * iwx + p10.b * wx) >> 8;
                int br = (p01.r * iwx + p11.r * wx) >> 8;
                int bg = (p01.g * iwx + p11.g * wx) >> 8;
                int bb = (p01.b * iwx + p11.b * wx) >> 8;

                int r = (tr * iwy + br * wy) >> 8;
                int g = (tg * iwy + bg * wy) >> 8;
                int b = (tb * iwy + bb * wy) >> 8;
                out[lx] = ((u32)r << 16) | ((u32)g << 8) | (u32)b;
            }
        }
        UnlockDC(chdc);

        dw = 0; dh = 0; dpitch = 0;
        dst = LockDC(mem_dc, &drc, &dw, &dh, &dpitch);
        if (!dst || dw < LS_W || dh < LS_H || dpitch < LS_W * 2) {
            if (dst) UnlockDC(mem_dc);
            break;
        }
        dbpp = (dpitch >= dw * 4) ? 4 : 2;
        for (ry = 0; ry < rows; ry++) {
            int ly = y0 + ry;
            int dy = ART_Y + ly;
            const u32 *in = strip + ry * ART_SZ;
            for (lx = 0; lx < ART_SZ; lx++) {
                if (!inside_round_rect(lx, ly, ART_SZ, ART_R)) continue;
                u32 rgb = in[lx];
                write_px(dst, dpitch, dbpp, ART_X + lx, dy,
                         (int)((rgb >> 16) & 0xffu),
                         (int)((rgb >> 8) & 0xffu),
                         (int)(rgb & 0xffu));
            }
        }
        UnlockDC(mem_dc);
    }
}

/* Replaces default-bg FillBitmapPartInBox so clock/date/battery partial erases match gradient */
__attribute__((section(".text.fiolock_erase")))
void fiolock_erase_part(HDC mem_dc, int xo, int yo, int w, int h, int bw, int bh, const void *bmp, int sx, int sy)
{
    int x0 = (xo < 0) ? 0 : xo;
    int y0 = (yo < 0) ? 0 : yo;
    int x1 = xo + w;
    int y1 = yo + h;
    if (x1 > LS_W) x1 = LS_W;
    if (y1 > LS_H) y1 = LS_H;
    if (x0 >= x1 || y0 >= y1) return;

    MG_RECT rc = { 0, 0, LS_W, LS_H };
    int dw = 0, dh = 0, dpitch = 0;
    u8 *dst = LockDC(mem_dc, &rc, &dw, &dh, &dpitch);
    if (!dst || dw < LS_W || dh < LS_H || dpitch < LS_W * 2) {
        if (dst) UnlockDC(mem_dc);
        FillBitmapPartInBox(mem_dc, xo, yo, w, h, bw, bh, bmp, sx, sy);
        return;
    }

    RGB c[4];
    load_cached_palette(c);

    int dbpp = (dpitch >= dw * 4) ? 4 : 2;
    fill_gradient_rect(dst, dpitch, dbpp, c, x0, y0, x1, y1);
    UnlockDC(mem_dc);
}

/* Card bg erase at 0x0066a8f8 / 0x0066a9cc: skip completely during marquee-only text ticks
 * ONLY if the full glass card is already drawn on mem_dc (ADDR_CARD_BG_VALID == 1). */
__attribute__((section(".text.fiolock_erase_card")))
void fiolock_erase_part_card(HDC mem_dc, int xo, int yo, int w, int h, int bw, int bh, const void *bmp, int sx, int sy)
{
    if (*(volatile u32 *)ADDR_MQ_ONLY_TEXT && *(volatile u32 *)ADDR_CARD_BG_VALID) return;
    fiolock_erase_part(mem_dc, xo, yo, w, h, bw, bh, bmp, sx, sy);
}

/* Translucent frosted glass playback controls card (replaces solid matte box) */
#define GLASS_PAD_BOTTOM        26

__attribute__((section(".text.fiolock_glass_card")))
void fiolock_draw_glass_card(HDC mem_dc, int xo, int yo, int w, int h, const void *bmp)
{
    int card_h = h + GLASS_PAD_BOTTOM;
    int x0 = (xo < 0) ? 0 : xo;
    int y0 = (yo < 0) ? 0 : yo;
    int x1 = xo + w;
    int y1 = yo + card_h;
    if (x1 > LS_W) x1 = LS_W;
    if (y1 > LS_H) y1 = LS_H;

    int only_text = (int)*(volatile u32 *)ADDR_MQ_ONLY_TEXT;
    int card_valid = (int)*(volatile u32 *)ADDR_CARD_BG_VALID;
    *(volatile u32 *)ADDR_MQ_ONLY_TEXT = 0u;
    if (only_text && card_valid) {
        if (y1 > MQ_TEXT_BAND_BOTTOM) y1 = MQ_TEXT_BAND_BOTTOM;
    }

    if (x0 >= x1 || y0 >= y1) return;

    int idle = fiolock_is_idle();

    MG_RECT rc = { 0, 0, LS_W, LS_H };
    int dw = 0, dh = 0, dpitch = 0;
    u8 *dst = LockDC(mem_dc, &rc, &dw, &dh, &dpitch);
    if (!dst || dw < LS_W || dh < LS_H || dpitch < LS_W * 2) {
        if (dst) UnlockDC(mem_dc);
        FillBoxWithBitmap(mem_dc, xo, yo, w, h, bmp);
        return;
    }

    RGB c[4];
    load_cached_palette(c);
    int dbpp = (dpitch >= dw * 4) ? 4 : 2;

    int cw = x1 - x0;
    int ch = y1 - y0;
    int py, px;

    for (py = y0; py < y1; py++) {
        int ly = py - yo;
        u32 ty = ((u32)py * 20972u) >> 16; /* py * 256 / 800 */
        ty = (ty * ty * (768u - 2u * ty)) >> 16;
        u32 iy = 256u - ty;

        int lr = (int)(((u32)c[0].r * iy + (u32)c[2].r * ty) >> 8);
        int lg = (int)(((u32)c[0].g * iy + (u32)c[2].g * ty) >> 8);
        int lb = (int)(((u32)c[0].b * iy + (u32)c[2].b * ty) >> 8);
        int rr = (int)(((u32)c[1].r * iy + (u32)c[3].r * ty) >> 8);
        int rg = (int)(((u32)c[1].g * iy + (u32)c[3].g * ty) >> 8);
        int rb = (int)(((u32)c[1].b * iy + (u32)c[3].b * ty) >> 8);

        u8 *row = dst + py * dpitch;
        int d0 = (py & 1) ? 3 : 0;
        int d1 = (py & 1) ? 1 : 2;

        for (px = x0; px < x1; px++) {
            int lx = px - xo;
            u32 tx = ((u32)px * 197379u) >> 18; /* px * 256 / 340 */
            u32 ix = 256u - tx;

            int r = (int)(((u32)lr * ix + (u32)rr * tx) >> 8);
            int g = (int)(((u32)lg * ix + (u32)rg * tx) >> 8);
            int b = (int)(((u32)lb * ix + (u32)rb * tx) >> 8);

            if (!idle && inside_round_rect_wh(lx, ly, w, card_h, GLASS_R)) {
                /* 70% gradient + 30% dark glass tint (10, 12, 18) */
                r = (r * 179 + 10 * 77) >> 8;
                g = (g * 179 + 12 * 77) >> 8;
                b = (b * 179 + 18 * 77) >> 8;

                int is_border = (lx == 0 || ly == 0 || lx == w - 1 || ly == card_h - 1 ||
                                 !inside_round_rect_wh(lx - 1, ly, w, card_h, GLASS_R) ||
                                 !inside_round_rect_wh(lx + 1, ly, w, card_h, GLASS_R) ||
                                 !inside_round_rect_wh(lx, ly - 1, w, card_h, GLASS_R) ||
                                 !inside_round_rect_wh(lx, ly + 1, w, card_h, GLASS_R));
                if (is_border) {
                    int rim = (ly < 2) ? 62 : 34;
                    r += rim;
                    g += rim;
                    b += rim;
                }
            }

            if (dbpp == 2) {
                int d = (px & 1) ? d1 : d0;
                int dr = (d - 1) << 1;
                int dg = (d - 1);
                r = clamp255(r + dr);
                g = clamp255(g + dg);
                b = clamp255(b + dr);
                ((u16 *)row)[px] = pack565(r, g, b);
            } else {
                r = clamp255(r);
                g = clamp255(g);
                b = clamp255(b);
                ((u32 *)row)[px] = 0xff000000u | ((u32)r << 16) | ((u32)g << 8) | (u32)b;
            }
        }
    }
    (void)cw;
    (void)ch;
    *(volatile u32 *)ADDR_CARD_BG_VALID = idle ? 0u : 1u;
    UnlockDC(mem_dc);
}

static u32 fiolock_compute_song_key(void)
{
    u8 *song = (u8 *)get_playing_song();
    if (!song) return 0u;
    u32 id = *(volatile u32 *)(song + 4);
    u32 dur = *(volatile u32 *)(song + 48);
    u32 ptr = (u32)song;
    return ptr ^ (id * 2654435761u) ^ (dur << 7);
}

static void fiolock_check_and_refresh(u8 *view, u8 *ls_data)
{
    if (!view || !ls_data) return;
    u32 sig = compute_cover_sig();
    u32 skey = fiolock_compute_song_key();
    u32 idle = (u32)fiolock_is_idle();
    volatile u32 *mq = (volatile u32 *)ADDR_MARQUEE_STATE;

    if (sig != *(volatile u32 *)ADDR_LAST_COV_SIG ||
        skey != *(volatile u32 *)ADDR_LAST_SONG_KEY ||
        idle != *(volatile u32 *)ADDR_LAST_IDLE) {
        int i;
        for (i = 0; i < 8; i++) mq[i] = 0u;
        *(volatile u32 *)ADDR_LAST_COV_SIG = sig;
        *(volatile u32 *)ADDR_LAST_SONG_KEY = skey;
        *(volatile u32 *)ADDR_LAST_IDLE = idle;
        fiolock_get_battery_view(view, 1);
        *(int *)(view + 140) = 1;
        *(u32 *)(ls_data + 304) |= 0x3fu; /* Redraw ALL layers */
        refresh_screen();
    }
}

__attribute__((section(".text.fiolock_mq_timer_cb")))
void fiolock_marquee_timer_cb(void *ctx)
{
    (void)ctx;
    u8 *view = (u8 *)*(volatile u32 *)ADDR_LS_VIEW_PTR;
    u8 *ls_data = (u8 *)*(volatile u32 *)ADDR_LS_DATA_PTR;
    if (!view || !ls_data) return;

    u32 pcnt = (*(volatile u32 *)ADDR_MQ_POLL_CNT) + 1u;
    *(volatile u32 *)ADDR_MQ_POLL_CNT = pcnt;
    if ((pcnt & 1u) == 0u) {
        u32 prev_sig = *(volatile u32 *)ADDR_LAST_COV_SIG;
        u32 prev_key = *(volatile u32 *)ADDR_LAST_SONG_KEY;
        u32 prev_idle = *(volatile u32 *)ADDR_LAST_IDLE;
        fiolock_check_and_refresh(view, ls_data);
        if (prev_sig != *(volatile u32 *)ADDR_LAST_COV_SIG ||
            prev_key != *(volatile u32 *)ADDR_LAST_SONG_KEY ||
            prev_idle != *(volatile u32 *)ADDR_LAST_IDLE) {
            return;
        }
    }

    if (fiolock_is_idle()) return;

    volatile u32 *mq = (volatile u32 *)ADDR_MARQUEE_STATE;
    int need_redraw = 0;
    int s;
    for (s = 0; s < 2; s++) {
        volatile u32 *st = mq + (s << 2);
        if (st[0] && st[3] > MARQUEE_MAX_W) {
            if (st[2] > 0) {
                st[2]--;
            } else {
                u32 period = st[3] + MARQUEE_GAP;
                u32 next_px = st[1] + MARQUEE_STEP_PX;
                if (next_px >= period) {
                    next_px = 0u;
                    st[2] = MARQUEE_INIT_PAUSE;
                }
                st[1] = next_px;
                need_redraw = 1;
            }
        }
    }
    if (need_redraw) {
        *(volatile u32 *)ADDR_MQ_ONLY_TEXT = 1u;
        *(int *)(view + 140) = 1;
        *(u32 *)(ls_data + 304) |= 0x10u; /* Redraw text band only; preserve buttons! */
        refresh_screen();
    }
}

__attribute__((section(".text.fiolock_create")))
void fiolock_on_create_hook(void)
{
    u8 *ls_data;
    u8 *view;
    __asm__ volatile(
        "lw %0, 24($s8)\n\t"
        "lw %1, 28($s8)"
        : "=r"(ls_data), "=r"(view)
    );

    volatile u32 *mq = (volatile u32 *)ADDR_MARQUEE_STATE;
    int i;
    for (i = 0; i < 8; i++) mq[i] = 0u;
    *(volatile u32 *)ADDR_LAST_COV_SIG = SENTINEL_FORCE_REDRAW;
    *(volatile u32 *)ADDR_LAST_SONG_KEY = SENTINEL_FORCE_REDRAW;
    *(volatile u32 *)ADDR_MQ_POLL_CNT = 0u;
    *(volatile u32 *)ADDR_LAST_IDLE = (u32)fiolock_is_idle();
    *(volatile u32 *)ADDR_LS_VIEW_PTR = (u32)view;
    *(volatile u32 *)ADDR_LS_DATA_PTR = (u32)ls_data;
    *(volatile u32 *)ADDR_MQ_ONLY_TEXT = 0u;
    *(volatile u32 *)ADDR_CARD_BG_VALID = 0u;

    init_theme_lock_screen();
    set_watcher_wait_for_cover();
    fioscrb_ensure_timer();

    if (*(volatile u32 *)ADDR_MQ_TIMER == 0u) {
        void *t = create_timer_service(MARQUEE_TIMER_MS, 0, (void *)0, fiolock_marquee_timer_cb);
        if (t) {
            set_exec_count(t, 0x7fffffff);
            start_new_job(t);
            *(volatile u32 *)ADDR_MQ_TIMER = (u32)t;
        }
    }
}

__attribute__((section(".text.fiolock_remove")))
void fiolock_on_remove_hook(void)
{
    *(volatile u32 *)ADDR_LS_VIEW_PTR = 0u;
    *(volatile u32 *)ADDR_LS_DATA_PTR = 0u;
    void *t = (void *)*(volatile u32 *)ADDR_MQ_TIMER;
    if (t) {
        cancel_timing(t);
        *(volatile u32 *)ADDR_MQ_TIMER = 0u;
    }
    remove_watcher_wait_for_cover();
    toolbar_show();
}

__attribute__((section(".text.fiolock_tick")))
int fiolock_tick_hook(void)
{
    u8 *view;
    u8 *ls_data;
    __asm__ volatile(
        "lw %0, 24($s8)\n\t"
        "lw %1, 28($s8)"
        : "=r"(view), "=r"(ls_data)
    );

    if (view && ls_data) {
        *(volatile u32 *)ADDR_LS_VIEW_PTR = (u32)view;
        *(volatile u32 *)ADDR_LS_DATA_PTR = (u32)ls_data;
        fiolock_check_and_refresh(view, ls_data);
    }
    return get_pedometer_service_status();
}

/* Omit trailing " %s" (AM/PM) in 24-hour mode so date/weekday stays centered */
__attribute__((section(".text.fiolock_fmt_date")))
int fiolock_fmt_date(char *buf, const char *fmt, int month, int day, const char *weekday, const char *ampm)
{
    if (get_time_mode() != 1) {
        char fbuf[32];
        int len = 0;
        while (fmt[len] != '\0' && len < 31) {
            fbuf[len] = fmt[len];
            len++;
        }
        fbuf[len] = '\0';
        if (len >= 3 && fbuf[len - 3] == ' ' && fbuf[len - 2] == '%' && fbuf[len - 1] == 's') {
            fbuf[len - 3] = '\0';
        }
        return sprintf(buf, fbuf, month, day, weekday);
    }
    return sprintf(buf, fmt, month, day, weekday, ampm);
}

/* Center clock vertically when nothing is playing */
__attribute__((section(".text.fiolock_set_clock_rect")))
void fiolock_set_clock_rect(MG_RECT *rc, int left, int top, int right, int bottom)
{
    int dy = fiolock_is_idle() ? IDLE_SHIFT_Y : 0;
    SetRect(rc, left, top + dy, right, bottom + dy);
}

/* Center date/weekday vertically when nothing is playing */
__attribute__((section(".text.fiolock_draw_date_text")))
int fiolock_draw_date_text(HDC hdc, const char *text, int len, MG_RECT *rc, int indent, u32 format, void *font)
{
    int dy = fiolock_is_idle() ? IDLE_SHIFT_Y : 0;
    if (dy && rc) {
        rc->top += dy;
        rc->bottom += dy;
    }
    return DrawTextEx2(hdc, text, len, rc, indent, format, font);
}

/* Position battery widget (id=1) dynamically to match clock & date */
__attribute__((section(".text.fiolock_get_battery_view")))
void *fiolock_get_battery_view(void *root, int id)
{
    MG_RECT *bat = (MG_RECT *)search_view_group_by_id(root, id);
    if (bat) {
        int h = bat->bottom - bat->top;
        int dy = fiolock_is_idle() ? IDLE_SHIFT_Y : 0;
        if (h > 0 && h < 200) {
            bat->top = BAT_BASE_Y + dy;
            bat->bottom = BAT_BASE_Y + dy + h;
        }
    }
    return bat;
}

/* Called from content_on_layout (leaf function) via fiolock_bat_layout_tramp */
__attribute__((section(".text.fiolock_layout_bat")))
void fiolock_layout_bat(MG_RECT *bat, int h, int w)
{
    int dy = fiolock_is_idle() ? IDLE_SHIFT_Y : 0;
    bat->left = 100;
    bat->top = BAT_BASE_Y + dy;
    bat->right = 100 + w;
    bat->bottom = BAT_BASE_Y + dy + h;
}

__asm__(
    ".section .text.fiolock_bat_layout_tramp, \"ax\", @progbits\n\t"
    ".globl fiolock_bat_layout_tramp\n\t"
    ".set noreorder\n\t"
    ".set nomacro\n\t"
    "fiolock_bat_layout_tramp:\n\t"
    "addiu $sp, $sp, -16\n\t"
    "sw    $ra, 12($sp)\n\t"
    "lw    $a0, 8($s8)\n\t"
    "lw    $a1, 16($s8)\n\t"
    "jal   fiolock_layout_bat\n\t"
    "lw    $a2, 12($s8)\n\t"
    "lw    $ra, 12($sp)\n\t"
    "j     0x00667bec\n\t"
    "addiu $sp, $sp, 16\n\t"
    ".set macro\n\t"
    ".set reorder\n\t"
    ".previous\n\t"
);

/* About screen branding (get_title idx=0/1) — zero .rodata relocs */
__attribute__((section(".text.fiolock_about_model")))
void fiolock_about_model(char *dst)
{
    dst[0]  = 'E'; dst[1]  = 'n'; dst[2]  = 'c'; dst[3]  = 'o';
    dst[4]  = 'r'; dst[5]  = 'e'; dst[6]  = ' '; dst[7]  = 'M';
    dst[8]  = '3'; dst[9]  = 'P'; dst[10] = 'r'; dst[11] = 'o';
    dst[12] = '\0';
}

static int fioset_is_dev_enabled(void);

__attribute__((section(".text.fiolock_about_fw")))
void fiolock_about_fw(char *dst)
{
    dst[0]  = 'F'; dst[1]  = 'W'; dst[2]  = ' '; dst[3]  = '1';
    dst[4]  = '.'; dst[5]  = '4'; dst[6]  = '.'; dst[7]  = '0';
    dst[8]  = '-'; dst[9]  = 'b'; dst[10] = 'e'; dst[11] = 't';
    dst[12] = 'a'; dst[13] = '.'; dst[14] = '9';
    if (fioset_is_dev_enabled()) {
        dst[15] = ' '; dst[16] = '['; dst[17] = 'D'; dst[18] = 'E';
        dst[19] = 'V'; dst[20] = ']'; dst[21] = '\0';
    } else {
        dst[15] = '\0';
    }
}

/* Horizontal marquee text renderer for lock screen title (slot 0) and artist (slot 1) */
static int fiolock_draw_marquee_slot(int slot, HDC hdc, const char *text, int len,
                                     MG_RECT *rc, int indent, u32 format, void *font)
{
    volatile u32 *st = (volatile u32 *)ADDR_MARQUEE_STATE + (slot << 2);
    if (!text || !rc) {
        st[0] = 0u;
        return DrawTextEx2(hdc, text, len, rc, indent, format, font);
    }

    MG_RECT meas = { 0, 0, 0x7fff, 0x7fff };
    caculate_text_size(hdc, text, &meas, 0x20u);
    int tw = meas.right - meas.left;

    if (tw <= MARQUEE_MAX_W) {
        st[0] = 0u;
        st[1] = 0u;
        st[2] = 0u;
        st[3] = (u32)(tw > 0 ? tw : 0);
        return DrawTextEx2(hdc, text, len, rc, indent, format, font);
    }

    /* Activate smooth continuous wrap-around marquee */
    if (!st[0] || st[3] != (u32)tw) {
        st[0] = 1u;
        st[1] = 0u;
        st[2] = MARQUEE_INIT_PAUSE;
        st[3] = (u32)tw;
    }

    int period = tw + MARQUEE_GAP;
    int pos = (int)rem_u32(st[1], (u32)period);

    MG_RECT clip = { MARQUEE_CLIP_L, rc->top - 2, MARQUEE_CLIP_R, rc->bottom + 2 };
    MG_RECT full = { 0, 0, LS_W, LS_H };
    SelectClipRect(hdc, &clip);

    MG_RECT r1 = { MARQUEE_CLIP_L - pos, rc->top, MARQUEE_CLIP_L - pos + tw + 8, rc->bottom };
    int ret = DrawTextEx2(hdc, text, len, &r1, indent, 0x20u, font);

    int x2 = MARQUEE_CLIP_L - pos + period;
    if (x2 < MARQUEE_CLIP_R) {
        MG_RECT r2 = { x2, rc->top, x2 + tw + 8, rc->bottom };
        DrawTextEx2(hdc, text, len, &r2, indent, 0x20u, font);
    }

    SelectClipRect(hdc, &full);
    return ret;
}

__attribute__((section(".text.fiolock_draw_title_marquee")))
int fiolock_draw_title_marquee(HDC hdc, const char *text, int len, MG_RECT *rc, int indent, u32 format, void *font)
{
    return fiolock_draw_marquee_slot(0, hdc, text, len, rc, indent, format, font);
}

__attribute__((section(".text.fiolock_draw_artist_marquee")))
int fiolock_draw_artist_marquee(HDC hdc, const char *text, int len, MG_RECT *rc, int indent, u32 format, void *font)
{
    return fiolock_draw_marquee_slot(1, hdc, text, len, rc, indent, format, font);
}

/* Home menu Category -> Music (all languages) */
__attribute__((section(".text.fiohome_music_name")))
const char *fiohome_music_name(void)
{
    char *dst = (char *)ADDR_MUSIC_LABEL;
    dst[0] = 'M'; dst[1] = 'u'; dst[2] = 's'; dst[3] = 'i';
    dst[4] = 'c'; dst[5] = '\0';
    return dst;
}

/* Home menu Shuffle All (Round 84 / v1.1.2-alpha.3) */
__attribute__((section(".text.fiohome_shuffle_name")))
const char *fiohome_shuffle_name(void)
{
    char *dst = (char *)ADDR_SHUFFLE_LABEL;
    dst[0]  = 'S'; dst[1]  = 'h'; dst[2]  = 'u'; dst[3]  = 'f';
    dst[4]  = 'f'; dst[5]  = 'l'; dst[6]  = 'e'; dst[7]  = ' ';
    dst[8]  = 'A'; dst[9]  = 'l'; dst[10] = 'l'; dst[11] = '\0';
    return dst;
}

__attribute__((section(".text.fiohome_shuffle_click")))
int fiohome_shuffle_all_onclick(void)
{
    int count = count_song_from_song_table(0);
    if (count <= 0) return 1;

    u32 *ids = (u32 *)malloc((u32)count << 3);
    if (!ids) return 1;

    query_ids_from_song_table(0, ids);

    u32 rnd = 0u;
    sqlite3_randomness(4, &rnd);
    u32 idx = rem_u32(rnd, (u32)count);
    /* query_song_table_id_cb stores each row with an 8-byte stride: word[0] = id */
    int song_id = (int)ids[idx << 1];
    free(ids);

    void *win = find_win_by_id(HOME_WIN_ID);
    if (win) window_block_msg(win, 1);

    set_play_mode(PLAY_MODE_RANDOM);
    int rc = play_through_db(song_id, 0, 0, 0, 0, 0);

    if (win) window_block_msg(win, 0);
    if (rc >= 0) show_new_playing_win();
    return 1;
}

/* Round 95 (v1.1.2-alpha.4): Ignore leading "The " when sorting Artists (iPod behavior)
 * Hooks ExecSql(sql, query_artist_code_callback, ds) @ 0x005b5d18 inside artist_load_data.
 * Works immediately on an existing song.db without rescanning:
 *   - Recomputes effective 3-byte ARTIST_CODE for "The ..." names (fixes A-Z sidebar).
 *   - Sorts (ds->names[i], ds->codes[i]) in-place via O(N log N) heapsort (zero malloc).
 *   - Preserves row 0 if ds->has_unknown (offset 164) != 0.
 *   - Displayed band names remain completely intact ("The Beatles", "The Drastics", ...). */
extern int ExecSql(const char *sql, void *cb, void *arg);

static inline u8 ascii_lower(u8 c)
{
    return (c >= 'A' && c <= 'Z') ? (u8)(c + 32) : c;
}

static inline const char *strip_leading_the(const char *s)
{
    if (!s) return s;
    if (ascii_lower((u8)s[0]) == 't' &&
        ascii_lower((u8)s[1]) == 'h' &&
        ascii_lower((u8)s[2]) == 'e' &&
        s[3] == ' ' &&
        s[4] != '\0') {
        const char *p = s + 4;
        while (*p == ' ') p++;
        if (*p != '\0') return p;
    }
    return s;
}

static inline int is_leading_the(const char *s)
{
    return strip_leading_the(s) != s;
}

static u32 compute_ascii_sort_code(const char *s)
{
    u32 c0 = ascii_lower((u8)s[0]);
    u32 c1 = c0 ? (u32)ascii_lower((u8)s[1]) : 0u;
    u32 c2 = c1 ? (u32)ascii_lower((u8)s[2]) : 0u;
    return (c0 << 16) | (c1 << 8) | c2;
}

static int artist_cmp_ignore_the(const char *a, const char *b)
{
    if (!a) return b ? -1 : 0;
    if (!b) return 1;

    const char *ka = strip_leading_the(a);
    const char *kb = strip_leading_the(b);
    while (*ka && *kb) {
        u8 ca = ascii_lower((u8)*ka);
        u8 cb = ascii_lower((u8)*kb);
        if (ca != cb) return (int)ca - (int)cb;
        ka++;
        kb++;
    }
    if (*ka != *kb) return (int)(u8)*ka - (int)(u8)*kb;

    /* Deterministic tie-break on full displayed name */
    const char *fa = a;
    const char *fb = b;
    while (*fa && *fb) {
        if (*fa != *fb) return (int)(u8)*fa - (int)(u8)*fb;
        fa++;
        fb++;
    }
    return (int)(u8)*fa - (int)(u8)*fb;
}

static inline void swap_artist_entry(char **names, u32 *codes, int i, int j)
{
    char *tn = names[i];
    names[i] = names[j];
    names[j] = tn;
    u32 tc = codes[i];
    codes[i] = codes[j];
    codes[j] = tc;
}

static void sift_down_artists(char **names, u32 *codes, int root, int end)
{
    for (;;) {
        int child = (root << 1) + 1;
        if (child > end) break;
        if (child + 1 <= end && artist_cmp_ignore_the(names[child], names[child + 1]) < 0) {
            child++;
        }
        if (artist_cmp_ignore_the(names[root], names[child]) < 0) {
            swap_artist_entry(names, codes, root, child);
            root = child;
        } else {
            break;
        }
    }
}

__attribute__((section(".text.fioartist_sort")))
int fioartist_sort_ignore_the(const char *sql, void *cb, void *ds)
{
    int rc = ExecSql(sql, cb, ds);
    if (!ds) return rc;

    int count = *(int *)((u8 *)ds + 0);
    char **names = *(char ***)((u8 *)ds + 4);
    u32 *codes = *(u32 **)((u8 *)ds + 8);
    int has_unknown = *(int *)((u8 *)ds + 164);

    if (!names || !codes || count <= 1) return rc;

    int start = (has_unknown && count > 1) ? 1 : 0;
    int m = count - start;
    if (m <= 1) return rc;

    char **n_arr = names + start;
    u32 *c_arr = codes + start;

    /* Recompute effective 3-byte ARTIST_CODE for names starting with "The " */
    int i;
    for (i = 0; i < m; i++) {
        const char *nm = n_arr[i];
        if (nm && is_leading_the(nm)) {
            c_arr[i] = compute_ascii_sort_code(strip_leading_the(nm));
        }
    }

    /* In-place O(N log N) heapsort — zero malloc, zero recursion */
    for (i = (m >> 1) - 1; i >= 0; i--) {
        sift_down_artists(n_arr, c_arr, i, m - 1);
    }
    for (i = m - 1; i > 0; i--) {
        swap_artist_entry(n_arr, c_arr, 0, i);
        sift_down_artists(n_arr, c_arr, 0, i - 1);
    }
    return rc;
}

/* ============================================================================
 * ROUND 96 (v1.2.1-beta.1):
 *   1. Hardware Screenshot (Vol+ + Power -> /mnt/sd_0/screenshots/encore_XXXX.bmp)
 *   2. Now Playing horizontal marquee scrolling (title & artist/album)
 *   3. Shuffle All session counter (S<pos> · <idx>/<total>, persists & decrements)
 *   4. Smart / Genre-Aware Shuffle ("Smooth Transitions") + Play Settings toggle
 * ============================================================================ */
#define ADDR_VOL_UP_TS       0x00b29b98u  /* u64 monotonic ms of last Vol+ KEYDOWN */
#define ADDR_SHUF_SESS_POS   0x00b29ba0u  /* u32 Shuffle All session position (1..N) */
#define ADDR_SMART_SHUF_CFG  0x00b29ba4u  /* u32 0=unloaded, 1=OFF, 2=ON (default) */
#define ADDR_NP_VIEW_PTR     0x00b29ba8u  /* u32 current Now Playing title_view */
#define ADDR_SCR_TIMER       0x00b29bacu  /* u32 one-shot screenshot timer */
#define ADDR_NP_TIMER        0x00b29bd0u  /* u32 one-shot NP scroll timer */
#define ADDR_SCR_BUF         0x00b29bb0u  /* 32 B scratch buffer (0x00b29bb0..0x00b29bcf) */
#define ADDR_DEV_TOOL_CFG    0x00b29bd4u  /* u32 0=unloaded, 1=OFF (default), 2=ON */
#define ADDR_DEV_TAP_COUNT   0x00b29bd8u  /* u32 consecutive taps on About FW version */
#define ADDR_DEV_TAP_MS      0x00b29be0u  /* u64 monotonic ms of last About FW tap */
#define ADDR_VOL_POPUP_PEND  0x00b29be8u  /* u32 1=defer show_volumn_setting_win until Vol+ KEYUP */
#define ADDR_NP_SEEKBAR_PTR  0x00b29becu  /* u32 current Now Playing touch_seek_bar view ptr */
#define ADDR_LAST_SONG_KEY   0x00b29bf0u  /* u32 cached song key for fast lock screen refresh */
#define ADDR_MQ_POLL_CNT     0x00b29bf4u  /* u32 marquee timer divider for track-change poll */
#define ADDR_NP_ACCENT_RGB   0x00b29bf8u  /* u32 cached Now Playing accent 0x00RRGGBB */
#define ADDR_NP_COV_SIG      0x00b29bfcu  /* u32 last cover sig used for NP accent */

typedef unsigned long long u64;
extern int get_play_mode(void);
extern const char *get_text(const char *file, const char *key);
extern u64 lg_os_ticks_64bit(void);
extern void power_key_screen_action(void);
extern void *get_cur_window(void);
extern void st_start_scroll(void *v);
extern void set_st_view_text(void *v, const char *s);
extern void text_view_set_text(void *v, const char *s);
extern void text_view_start_scroll(void *v);
extern void disp_update_play_idx(void *tv, int idx);
extern int get_random_next(void);
extern int get_random_pre(void);
extern void draw_list_item_with_text_value(void *v, void *t_cb, void *t_arg, void *v_cb, void *v_arg);
extern void dismiss_window_id_wrap(int id);
extern void av_delay(int ticks);
extern int text_view_need_scroll(void *v);
extern void play_setting_item_draw_orig(void *a0, void *v, void *a2, void *a3);
extern int play_setting_item_click_orig(void *v, void *a1, void *a2);
extern int open64(const char *path, int flags, ...);
extern int close(int fd);
extern int read(int fd, void *buf, u32 count);
extern int write(int fd, const void *buf, u32 count);
extern int ioctl(int fd, unsigned long req, void *arg);
extern int mkdir(const char *path, u32 mode);
extern int access(const char *path, int mode);
extern int is_file_exit(const char *path);
extern int about_item_click_orig(void *v, void *a1, void *a2);
extern void show_volumn_setting_win(void);
extern void *get_playing_song(void);
extern void *get_playing_song_code_info(void);
extern void *create_touch_seek_bar_ex(int w, int h, void *sbl, void *sbr, void *d1, void *d2, int flag);
extern void seek_bar_on_draw_orig(HDC hdc, void *view, int ox, int oy);

__attribute__((section(".text.fiokey_on_vol_key")))
void fiokey_on_vol_key(int msg, int key)
{
    if (key == 105) {
        if (msg == 16) {
            *(volatile u64 *)ADDR_VOL_UP_TS = lg_os_ticks_64bit();
            *(volatile u32 *)ADDR_VOL_POPUP_PEND = 0u;
        } else if (msg == 18) {
            *(volatile u64 *)ADDR_VOL_UP_TS = 0ULL;
            if (*(volatile u32 *)ADDR_VOL_POPUP_PEND) {
                *(volatile u32 *)ADDR_VOL_POPUP_PEND = 0u;
                show_volumn_setting_win();
            }
        }
    }
}

__attribute__((section(".text.fioscr_defer_vol_popup")))
void fioscr_defer_vol_popup(void)
{
    /* Defer volume bar display until Vol+ release so screenshots never flash it */
    *(volatile u32 *)ADDR_VOL_POPUP_PEND = 1u;
}

/* Leaf-safe trampoline hooked at 0x004aac6c (jal get_cur_window inside volumn_key_handler) */
__asm__(
    ".section .text.fiokey_vol_tramp, \"ax\", @progbits\n"
    ".globl fiokey_vol_tramp\n"
    ".set noreorder\n"
    "fiokey_vol_tramp:\n"
    "  addiu $sp, $sp, -24\n"
    "  sw    $ra, 20($sp)\n"
    "  lw    $a0, 48($s8)\n"
    "  lw    $a1, 52($s8)\n"
    "  jal   fiokey_on_vol_key\n"
    "  nop\n"
    "  lw    $ra, 20($sp)\n"
    "  addiu $sp, $sp, 24\n"
    "  j     get_cur_window\n"
    "  nop\n"
    ".set reorder\n"
);

__attribute__((section(".text.fioscr_capture_bmp")))
void fioscr_capture_bmp(void)
{
    char dir[24] = {
        '/','m','n','t','/','s','d','_','0','/',
        's','c','r','e','e','n','s','h','o','t','s','\0'
    };
    mkdir(dir, 0755u);

    char path[48];
    int idx = 1;
    int found = 0;
    for (; idx <= 9999; idx++) {
        char fmt[36] = {
            '/','m','n','t','/','s','d','_','0','/',
            's','c','r','e','e','n','s','h','o','t','s','/',
            'e','n','c','o','r','e','_','%','0','4','d','.','b','m'
        };
        char fmt2[40];
        int k;
        for (k = 0; k < 36; k++) fmt2[k] = fmt[k];
        fmt2[36] = 'p';
        fmt2[37] = '\0';
        sprintf(path, fmt2, idx);
        if (access(path, 0) != 0) {
            found = 1;
            break;
        }
    }
    if (!found) return;

    char fb_path[12] = { '/','d','e','v','/','f','b','0','\0' };
    int fb = open64(fb_path, 0); /* O_RDONLY */
    if (fb < 0) return;

    u32 vinfo[40];
    int i;
    for (i = 0; i < 40; i++) vinfo[i] = 0u;
    u32 w = 340u, h = 800u, bpp = 32u;
    if (ioctl(fb, 0x4600u /* FBIOGET_VSCREENINFO */, vinfo) == 0) {
        if (vinfo[0] > 0u && vinfo[0] <= 1024u) w = vinfo[0];
        if (vinfo[1] > 0u && vinfo[1] <= 1024u) h = vinfo[1];
        if (vinfo[6] == 16u || vinfo[6] == 32u) bpp = vinfo[6];
    }

    u32 row_bytes_in = w * (bpp >> 3);
    u32 row_bytes_out = (w * 3u + 3u) & ~3u;
    u32 img_size = row_bytes_out * h;
    u8 *bgr = (u8 *)malloc(img_size);
    u8 *line = (u8 *)malloc(row_bytes_in);
    if (!bgr || !line) {
        if (bgr) free(bgr);
        if (line) free(line);
        close(fb);
        return;
    }

    u32 y;
    for (y = 0; y < h; y++) {
        u32 got = 0;
        while (got < row_bytes_in) {
            int r = read(fb, line + got, row_bytes_in - got);
            if (r <= 0) break;
            got += (u32)r;
        }
        u8 *dst = bgr + (h - 1u - y) * row_bytes_out;
        u32 x;
        if (bpp == 32u) {
            for (x = 0; x < w; x++) {
                dst[x * 3u + 0u] = line[x * 4u + 0u];
                dst[x * 3u + 1u] = line[x * 4u + 1u];
                dst[x * 3u + 2u] = line[x * 4u + 2u];
            }
        } else {
            for (x = 0; x < w; x++) {
                u16 p = (u16)line[x * 2u] | ((u16)line[x * 2u + 1u] << 8);
                dst[x * 3u + 0u] = (u8)((p & 0x1Fu) << 3);
                dst[x * 3u + 1u] = (u8)(((p >> 5) & 0x3Fu) << 2);
                dst[x * 3u + 2u] = (u8)(((p >> 11) & 0x1Fu) << 3);
            }
        }
    }
    close(fb);
    free(line);

    int out = open64(path, 0x0301 /* MIPS O_WRONLY|O_CREAT|O_TRUNC */, 0644);
    if (out >= 0) {
        u8 hdr[54];
        for (i = 0; i < 54; i++) hdr[i] = 0;
        u32 file_sz = 54u + img_size;
        hdr[0] = 'B'; hdr[1] = 'M';
        hdr[2] = (u8)(file_sz); hdr[3] = (u8)(file_sz >> 8);
        hdr[4] = (u8)(file_sz >> 16); hdr[5] = (u8)(file_sz >> 24);
        hdr[10] = 54;
        hdr[14] = 40;
        hdr[18] = (u8)(w); hdr[19] = (u8)(w >> 8);
        hdr[22] = (u8)(h); hdr[23] = (u8)(h >> 8);
        hdr[26] = 1;
        hdr[28] = 24;
        hdr[34] = (u8)(img_size); hdr[35] = (u8)(img_size >> 8);
        hdr[36] = (u8)(img_size >> 16); hdr[37] = (u8)(img_size >> 24);
        write(out, hdr, 54u);
        u32 off = 0;
        while (off < img_size) {
            int w_res = write(out, bgr + off, img_size - off);
            if (w_res <= 0) break;
            off += (u32)w_res;
        }
        close(out);
    }
    free(bgr);
}

static void fioscr_timer_cb(void *arg)
{
    (void)arg;
    u32 t = *(volatile u32 *)ADDR_SCR_TIMER;
    if (t) {
        cancel_timing((void *)t);
    }
    fioscr_capture_bmp();
}

__attribute__((section(".text.fiokey_power_screen_hook")))
void fiokey_power_screen_hook(void)
{
    u64 ts = *(volatile u64 *)ADDR_VOL_UP_TS;
    if (ts != 0ULL) {
        u64 now = lg_os_ticks_64bit();
        if (now >= ts && (now - ts) < 1500ULL) {
            *(volatile u64 *)ADDR_VOL_UP_TS = 0ULL;
            *(volatile u32 *)ADDR_VOL_POPUP_PEND = 0u;
            if (find_win_by_id(96)) {
                dismiss_window_id_wrap(96);
                refresh_screen();
                u32 t = *(volatile u32 *)ADDR_SCR_TIMER;
                if (!t) {
                    t = (u32)create_timer_service(250, 0, (void *)0, (void *)fioscr_timer_cb);
                    *(volatile u32 *)ADDR_SCR_TIMER = t;
                }
                if (t) {
                    set_exec_count((void *)t, 1);
                    start_new_job((void *)t);
                    return;
                }
            }
            fioscr_capture_bmp();
            return;
        }
    }
    power_key_screen_action();
}

static void fionp_scroll_timer_cb(void *arg)
{
    (void)arg;
    u32 t = *(volatile u32 *)ADDR_NP_TIMER;
    if (t) {
        cancel_timing((void *)t);
    }
    void *tv = (void *)(*(volatile u32 *)ADDR_NP_VIEW_PTR);
    if (!tv) return;
    void *v1 = search_view_group_by_id(tv, 1);
    if (v1) {
        u32 st = *(u32 *)((u8 *)v1 + 128);
        if (st) *(int *)(st + 28) = 1;
        st_start_scroll(v1);
    }
    void *v2 = search_view_group_by_id(tv, 2);
    if (v2) {
        text_view_need_scroll(v2);
        text_view_start_scroll(v2);
    }
}

__attribute__((section(".text.fionp_update_title")))
void fionp_update_title(void *title_view, const char *title)
{
    *(volatile u32 *)ADDR_NP_VIEW_PTR = (u32)title_view;
    void *v = search_view_group_by_id(title_view, 1);
    if (v) {
        set_st_view_text(v, title);
        u32 st = *(u32 *)((u8 *)v + 128);
        if (st) *(int *)(st + 28) = 1;
        st_start_scroll(v);
    }
    u32 t = *(volatile u32 *)ADDR_NP_TIMER;
    if (!t) {
        t = (u32)create_timer_service(400, 0, (void *)0, (void *)fionp_scroll_timer_cb);
        *(volatile u32 *)ADDR_NP_TIMER = t;
    }
    if (t) {
        set_exec_count((void *)t, 1);
        start_new_job((void *)t);
    }
    u8 *ls_v = (u8 *)*(volatile u32 *)ADDR_LS_VIEW_PTR;
    u8 *ls_d = (u8 *)*(volatile u32 *)ADDR_LS_DATA_PTR;
    if (ls_v && ls_d) {
        fiolock_check_and_refresh(ls_v, ls_d);
    }
    fioscrb_ensure_timer();
}

__attribute__((section(".text.fionp_update_artist")))
void fionp_update_artist(void *title_view, const char *artist)
{
    *(volatile u32 *)ADDR_NP_VIEW_PTR = (u32)title_view;
    void *v = search_view_group_by_id(title_view, 2);
    if (v) {
        text_view_set_text(v, artist);
        text_view_need_scroll(v);
        text_view_start_scroll(v);
    }
}

static u32 fionp_get_accent_rgb(void)
{
    u32 sig = compute_cover_sig();
    if (sig == 0u) return 0x008ab4f8u;
    if (sig == *(volatile u32 *)ADDR_NP_COV_SIG) {
        u32 cached = *(volatile u32 *)ADDR_NP_ACCENT_RGB;
        if (cached != 0u) return cached;
    }

    int ctype = get_cover_using_type();
    if (!ctype) return 0x008ab4f8u;
    HDC chdc = get_playing_cover_hdc();
    if (chdc == 0 || chdc == -1) return 0x008ab4f8u;

    int cw = 0, ch = 0;
    share_info_get_size(&cw, &ch);
    if (cw < 16 || ch < 16 || cw > 1024 || ch > 1024) return 0x008ab4f8u;

    MG_RECT rc = { 0, 0, cw, ch };
    int lw = 0, lh = 0, lpitch = 0;
    u8 *px = LockDC(chdc, &rc, &lw, &lh, &lpitch);
    if (!px || lw < 16 || lh < 16 || lpitch < lw * 2) {
        if (px) UnlockDC(chdc);
        return 0x008ab4f8u;
    }
    int bpp = (lpitch >= lw * 4) ? 4 : 2;
    u32 sr = 0, sg = 0, sb = 0, cnt = 0;
    int gy, gx;
    for (gy = 0; gy < 4; gy++) {
        int y = (((gy << 2) + 1) * lh + (lh >> 1)) >> 4;
        if (y >= lh) y = lh - 1;
        for (gx = 0; gx < 4; gx++) {
            int x = (((gx << 2) + 1) * lw + (lw >> 1)) >> 4;
            if (x >= lw) x = lw - 1;
            RGB c = read_px(px, lpitch, bpp, x, y);
            sr += (u32)c.r; sg += (u32)c.g; sb += (u32)c.b; cnt++;
        }
    }
    UnlockDC(chdc);
    if (!cnt) return 0x008ab4f8u;

    RGB acc;
    acc.r = (int)(sr >> 4);
    acc.g = (int)(sg >> 4);
    acc.b = (int)(sb >> 4);
    tone_color(&acc, 245, 135, 115);
    u32 packed = ((u32)clamp255(acc.r) << 16) | ((u32)clamp255(acc.g) << 8) | (u32)clamp255(acc.b);
    if (packed == 0u) packed = 0x008ab4f8u;
    *(volatile u32 *)ADDR_NP_COV_SIG = sig;
    *(volatile u32 *)ADDR_NP_ACCENT_RGB = packed;
    return packed;
}

__attribute__((section(".text.fionp_seek_bar_draw_hook")))
void fionp_seek_bar_draw_hook(HDC hdc, void *view, int ox, int oy)
{
    seek_bar_on_draw_orig(hdc, view, ox, oy);
    if (!view || view != (void *)*(volatile u32 *)ADDR_NP_SEEKBAR_PTR) return;

    u8 *data = *(u8 **)((u8 *)view + 176);
    if (!data) return;
    int bar_w = *(int *)(data + 0);
    int bar_h = *(int *)(data + 4);
    if (bar_w < 40 || bar_w > 340 || bar_h < 2 || bar_h > 80) return;

    /* Compute dynamic cover accent BEFORE locking hdc (max_lock_depth=1) */
    u32 acc_rgb = fionp_get_accent_rgb();
    int ar = (int)((acc_rgb >> 16) & 0xffu);
    int ag = (int)((acc_rgb >> 8) & 0xffu);
    int ab = (int)(acc_rgb & 0xffu);

    /* Use the exact dx/dy destination rect computed by seek_bar_on_draw for BitBlt */
    int dx = *(int *)(data + 52);
    int dy = *(int *)(data + 56);
    MG_RECT rc = { dx, dy, dx + bar_w, dy + bar_h };
    int lw = 0, lh = 0, lpitch = 0;
    u8 *dst = LockDC(hdc, &rc, &lw, &lh, &lpitch);
    if (!dst || lw < 40 || lh < 2 || lpitch < lw * 2) {
        if (dst) UnlockDC(hdc);
        return;
    }
    int bpp = (lpitch >= lw * 4) ? 4 : 2;
    int y, x;
    for (y = 0; y < lh; y++) {
        for (x = 0; x < lw; x++) {
            RGB p = read_px(dst, lpitch, bpp, x, y);
            if (p.r > 110 && p.r > p.g + 45 && p.r > p.b + 45) {
                int nr = clamp255(div_s32(ar * p.r, 240));
                int ng = clamp255(div_s32(ag * p.r, 240));
                int nb = clamp255(div_s32(ab * p.r, 240));
                write_px(dst, lpitch, bpp, x, y, nr, ng, nb);
            }
        }
    }
    UnlockDC(hdc);
}

__attribute__((section(".text.fionp_create_seek_bar_hook")))
void *fionp_create_seek_bar_hook(int w, int h, void *sbl, void *sbr, void *d1, void *d2, int flag)
{
    void *sb = create_touch_seek_bar_ex(w, h, sbl, sbr, d1, d2, flag);
    if (sb) {
        *(volatile u32 *)ADDR_NP_SEEKBAR_PTR = (u32)sb;
        *(void **)((u8 *)sb + 48) = (void *)fionp_seek_bar_draw_hook;
    }
    return sb;
}

static void fioshuf_save_u32_file(const char *path, u32 val)
{
    int fd = open64(path, 0x0301 /* MIPS O_WRONLY|O_CREAT|O_TRUNC */, 0644);
    if (fd >= 0) {
        write(fd, &val, 4u);
        close(fd);
    }
}

static u32 fioshuf_load_u32_file(const char *path, u32 def_val)
{
    u32 val = def_val;
    int fd = open64(path, 0 /* O_RDONLY */);
    if (fd >= 0) {
        u32 tmp = 0;
        if (read(fd, &tmp, 4u) == 4) {
            val = tmp;
        }
        close(fd);
    }
    return val;
}

static void fiosmart_get_cfg_path(char *p)
{
    const char s[27] = {
        '/','d','a','t','a','/','u','s','e','r','f','s','/',
        'e','n','c','o','r','e','_','c','f','g','.','d','a','t'
    };
    int i;
    for (i = 0; i < 27; i++) p[i] = s[i];
    p[27] = '\0';
}

static int fiosmart_is_enabled(void)
{
    u32 cfg = *(volatile u32 *)ADDR_SMART_SHUF_CFG;
    if (cfg == 0u) {
        char p[32];
        fiosmart_get_cfg_path(p);
        cfg = fioshuf_load_u32_file(p, 2u); /* default ON (2 = Smooth Transitions) */
        if (cfg != 1u && cfg != 2u) cfg = 2u;
        *(volatile u32 *)ADDR_SMART_SHUF_CFG = cfg;
    }
    return cfg == 2u;
}

extern int get_random_db_next_orig(void);
extern int get_random_db_pre_orig(void);

__attribute__((section(".text.fioshuf_get_next_hook")))
int fioshuf_get_next_hook(void)
{
    return get_random_next();
}

__attribute__((section(".text.fioshuf_get_pre_hook")))
int fioshuf_get_pre_hook(void)
{
    return get_random_pre();
}

__attribute__((section(".text.fioshuf_db_next_hook")))
int fioshuf_db_next_hook(void)
{
    int n = *(volatile int *)0x00af1164u;
    u32 *ids = *(u32 * volatile *)0x00af1154u;
    if (n <= 0 || !ids) {
        return get_random_db_next_orig();
    }
    int cur = *(volatile int *)0x00af1168u;
    cur = (cur + 1 >= n) ? 0 : (cur + 1);
    *(volatile int *)0x00af1168u = cur;
    *(volatile int *)0x00af1158u = cur;
    *(volatile int *)0x00af1160u = cur;
    return (int)ids[cur];
}

__attribute__((section(".text.fioshuf_db_pre_hook")))
int fioshuf_db_pre_hook(void)
{
    int n = *(volatile int *)0x00af1164u;
    u32 *ids = *(u32 * volatile *)0x00af1154u;
    if (n <= 0 || !ids) {
        return get_random_db_pre_orig();
    }
    int cur = *(volatile int *)0x00af1168u;
    cur = (cur <= 0) ? (n - 1) : (cur - 1);
    *(volatile int *)0x00af1168u = cur;
    *(volatile int *)0x00af1158u = cur;
    *(volatile int *)0x00af1160u = cur;
    return (int)ids[cur];
}

__attribute__((section(".text.fionp_update_idx")))
void fionp_update_idx(void *title_view, int idx)
{
    if (get_play_mode() == 4) {
        u32 cur = *(volatile u32 *)0x00af1168u;
        u32 total = *(volatile u32 *)0x00af1164u;
        u32 sess = cur + 1u;
        if (total > 0u && sess > total) sess = total;
        void *v = search_view_group_by_id(title_view, 3);
        if (v) {
            char *buf = (char *)ADDR_SCR_BUF;
            char fmt[4] = { '%','u','\0' };
            sprintf(buf, fmt, sess);
            text_view_set_text(v, buf);
            return;
        }
    }
    disp_update_play_idx(title_view, idx);
}

/* --- Smart / Genre-Aware Shuffle ("Smooth Transitions") --- */
typedef struct {
    u32 id;
    u16 artist_h;
    u8  energy;   /* 0=chill, 1=mid-chill, 2=mid, 3=upbeat, 4=intense, 255=wildcard */
    u8  genre_h;
} SmartRow;

typedef struct {
    SmartRow *rows;
    u32 count;
    u32 cap;
} SmartCtx;

static u8 str_contains_lc(const char *s, const char *sub)
{
    if (!s) return 0;
    int i;
    for (i = 0; s[i]; i++) {
        int j = 0;
        while (sub[j] && s[i + j]) {
            u8 c = (u8)s[i + j];
            if (c >= 'A' && c <= 'Z') c += 32;
            if (c != (u8)sub[j]) break;
            j++;
        }
        if (sub[j] == '\0') return 1;
    }
    return 0;
}

static u8 classify_genre_energy(const char *g, u8 *out_gh)
{
    if (!g || !g[0]) {
        *out_gh = 0;
        return 255;
    }
    u32 h = 2166136261u;
    int i;
    for (i = 0; g[i]; i++) {
        u8 c = (u8)g[i];
        if (c == ' ' && g[i + 1] == '\0') break;
        if (c >= 'A' && c <= 'Z') c += 32;
        h = (h ^ c) * 16777619u;
    }
    *out_gh = (u8)((h ^ (h >> 8)) & 0xFFu);

    char k_hard[9] = { 'h','a','r','d','c','o','r','e','\0' };
    char k_met[6]  = { 'm','e','t','a','l','\0' };
    char k_punk[5] = { 'p','u','n','k','\0' };
    char k_elec[6] = { 'e','l','e','c','t','\0' };
    char k_rock[5] = { 'r','o','c','k','\0' };
    char k_ind[6]  = { 'i','n','d','i','e','\0' };
    char k_alt[6]  = { 'a','l','t','e','r','\0' };
    char k_ska[4]  = { 's','k','a','\0' };
    char k_reg[7]  = { 'r','e','g','g','a','e','\0' };
    char k_dub[4]  = { 'd','u','b','\0' };
    char k_jaz[5]  = { 'j','a','z','z','\0' };
    char k_amb[6]  = { 'a','m','b','i','e','\0' };
    char k_cla[6]  = { 'c','l','a','s','s','\0' };
    char k_aco[6]  = { 'a','c','o','u','s','\0' };

    if (str_contains_lc(g, k_hard) || str_contains_lc(g, k_met)) return 4;
    if (str_contains_lc(g, k_punk) || str_contains_lc(g, k_elec)) return 3;
    if (str_contains_lc(g, k_ska) || str_contains_lc(g, k_rock) ||
        str_contains_lc(g, k_ind) || str_contains_lc(g, k_alt)) return 2;
    if (str_contains_lc(g, k_reg) || str_contains_lc(g, k_dub) ||
        str_contains_lc(g, k_jaz) || str_contains_lc(g, k_amb) ||
        str_contains_lc(g, k_cla) || str_contains_lc(g, k_aco)) return 0;
    return 1;
}

static u16 hash_artist_16(const char *a)
{
    if (!a) return 0;
    u32 h = 2166136261u;
    int i;
    for (i = 0; a[i]; i++) {
        u8 c = (u8)a[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        h = (h ^ c) * 16777619u;
    }
    return (u16)((h ^ (h >> 16)) & 0xFFFFu);
}

static int smart_sql_cb(void *arg, int argc, char **argv, char **col)
{
    (void)col;
    SmartCtx *ctx = (SmartCtx *)arg;
    if (!ctx || argc < 3 || ctx->count >= ctx->cap || !argv[0]) return 0;
    u32 id = 0;
    const char *p = argv[0];
    while (*p >= '0' && *p <= '9') {
        id = id * 10u + (u32)(*p - '0');
        p++;
    }
    SmartRow *r = &ctx->rows[ctx->count++];
    r->id = id;
    r->energy = classify_genre_energy(argv[1], &r->genre_h);
    r->artist_h = hash_artist_16(argv[2]);
    return 0;
}

static const SmartRow *smart_find_id(const SmartRow *rows, u32 n, u32 id)
{
    u32 lo = 0, hi = n;
    while (lo < hi) {
        u32 mid = lo + ((hi - lo) >> 1);
        if (rows[mid].id < id) lo = mid + 1u;
        else if (rows[mid].id > id) hi = mid;
        else return &rows[mid];
    }
    return (const SmartRow *)0;
}

__attribute__((section(".text.fioshuf_post_init_db")))
void fioshuf_post_init_db(void *perm)
{
    u32 count = *(volatile u32 *)0x00af1164u;
    u32 *rand_ids = *(u32 * volatile *)0x00af1154u;
    u32 *rand_perm = *(u32 * volatile *)0x00af116cu;
    u32 cur_pos = *(volatile u32 *)0x00af1168u;

    /* Move starting track to shuffle index 0 so session counter starts at 1/N */
    if (rand_ids && rand_perm && count > 1u && cur_pos < count && cur_pos > 0u) {
        u32 ti = rand_ids[0];
        rand_ids[0] = rand_ids[cur_pos];
        rand_ids[cur_pos] = ti;
        u32 tp = rand_perm[0];
        rand_perm[0] = rand_perm[cur_pos];
        rand_perm[cur_pos] = tp;
        *(volatile u32 *)0x00af1168u = 0u;
        *(volatile u32 *)0x00af115cu = 0u;
        *(volatile u32 *)0x00af1160u = 1u;
        *(volatile u32 *)0x00af1158u = 1u;
    }

    if (fiosmart_is_enabled() && rand_ids && rand_perm && count > 2u && count <= 32768u) {
        SmartCtx ctx;
        ctx.cap = count + 64u;
        ctx.count = 0u;
        ctx.rows = (SmartRow *)malloc(ctx.cap * sizeof(SmartRow));
        if (ctx.rows) {
            char sql[40] = {
                'S','E','L','E','C','T',' ','I','D',',','G','E','N','R','E',',',
                'A','R','T','I','S','T',' ','F','R','O','M',' ','S','O','N','G',
                ' ','O','R','D','E','R',' ','B'
            };
            char sql2[48];
            int k;
            for (k = 0; k < 40; k++) sql2[k] = sql[k];
            sql2[40] = 'Y'; sql2[41] = ' '; sql2[42] = 'I'; sql2[43] = 'D'; sql2[44] = '\0';
            ExecSql(sql2, (void *)smart_sql_cb, &ctx);

            if (ctx.count > 2u) {
                u32 i;
                for (i = 0u; i + 1u < count; i++) {
                    const SmartRow *cur_r = smart_find_id(ctx.rows, ctx.count, rand_ids[i]);
                    if (!cur_r) continue;
                    u32 best_j = i + 1u;
                    int best_score = 9999;
                    u32 limit = i + 16u;
                    if (limit > count) limit = count;
                    u32 j;
                    for (j = i + 1u; j < limit; j++) {
                        const SmartRow *cand = smart_find_id(ctx.rows, ctx.count, rand_ids[j]);
                        if (!cand) continue;
                        int score = 0;
                        if (cur_r->energy != 255 && cand->energy != 255) {
                            int d = (int)cur_r->energy - (int)cand->energy;
                            if (d < 0) d = -d;
                            score += d * 10;
                            if (cur_r->genre_h == cand->genre_h) score -= 5;
                        } else {
                            score += 4;
                        }
                        if (cand->artist_h != 0 && cand->artist_h == cur_r->artist_h) {
                            score += 25;
                        }
                        if (score < best_score) {
                            best_score = score;
                            best_j = j;
                            if (score <= -5) break;
                        }
                    }
                    if (best_j != i + 1u) {
                        u32 ti = rand_ids[i + 1u];
                        rand_ids[i + 1u] = rand_ids[best_j];
                        rand_ids[best_j] = ti;
                        u32 tp = rand_perm[i + 1u];
                        rand_perm[i + 1u] = rand_perm[best_j];
                        rand_perm[best_j] = tp;
                    }
                }
            }
            free(ctx.rows);
        }
    }

    if (perm) free(perm);
}

__attribute__((section(".text.fioplay_setting_count")))
int fioplay_setting_count(void *a0)
{
    (void)a0;
    return 10;
}

static const char *fioplay_get_title_cb(void *v, void *arg)
{
    (void)v; (void)arg;
    char f[8] = { 'p','l','a','y','s','e','t','\0' };
    char k_lbl[16] = { 's','m','o','o','t','h','_','s','h','u','f','f','l','e','\0' };
    const char *s = get_text(f, k_lbl);
    if (!s || !s[0]) {
        char *fb = (char *)ADDR_SCR_BUF;
        const char def_s[15] = { 'S','m','o','o','t','h',' ','s','h','u','f','f','l','e','\0' };
        int i;
        for (i = 0; i < 15; i++) fb[i] = def_s[i];
        return fb;
    }
    return s;
}

static const char *fioplay_get_val_cb(void *v, void *arg)
{
    (void)v; (void)arg;
    char f[8] = { 'p','l','a','y','s','e','t','\0' };
    char k_on[4]  = { 'o','n','\0' };
    char k_off[4] = { 'o','f','f','\0' };
    return get_text(f, fiosmart_is_enabled() ? k_on : k_off);
}

__attribute__((section(".text.fioplay_setting_draw")))
void fioplay_setting_draw(void *a0, void *view, void *a2, void *a3)
{
    if (view && *(int *)((u8 *)view + 132) == 9) {
        if (*(int *)((u8 *)view + 140) != 0) {
            *(int *)((u8 *)view + 140) = 0;
            void *priv = *(void **)((u8 *)view + 128);
            void *font24 = priv ? *(void **)((u8 *)priv + 4) : (void *)0;
            void *font21 = priv ? *(void **)((u8 *)priv + 8) : (void *)0;
            if (font24 && font21) {
                draw_list_item_with_text_value(view, (void *)fioplay_get_title_cb, font24,
                                               (void *)fioplay_get_val_cb, font21);
            }
        }
    }
    play_setting_item_draw_orig(a0, view, a2, a3);
}

__attribute__((section(".text.fioplay_setting_click")))
int fioplay_setting_click(void *view, void *a1, void *a2)
{
    if (view && *(int *)((u8 *)view + 132) == 9) {
        u32 next_cfg = fiosmart_is_enabled() ? 1u : 2u;
        *(volatile u32 *)ADDR_SMART_SHUF_CFG = next_cfg;
        char p[32];
        fiosmart_get_cfg_path(p);
        fioshuf_save_u32_file(p, next_cfg);
        *(int *)((u8 *)view + 140) = 1;
        refresh_screen();
        return 0;
    }
    return play_setting_item_click_orig(view, a1, a2);
}

static void fioset_get_dev_cfg_path(char *p)
{
    const char s[29] = {
        '/','d','a','t','a','/','u','s','e','r','f','s','/',
        'e','n','c','o','r','e','_','d','e','v','_','t','o','o','l','s'
    };
    int i;
    for (i = 0; i < 29; i++) p[i] = s[i];
    p[29] = '\0';
}

static int fioset_is_dev_enabled(void)
{
    u32 cfg = *(volatile u32 *)ADDR_DEV_TOOL_CFG;
    if (cfg == 0u) {
        char p[32];
        fioset_get_dev_cfg_path(p);
        u32 v = fioshuf_load_u32_file(p, 1u);
        cfg = (v == 2u) ? 2u : 1u; /* OFF by default for regular users */
        *(volatile u32 *)ADDR_DEV_TOOL_CFG = cfg;
    }
    return (cfg == 2u);
}

__attribute__((section(".text.fioset_check_dev_tool")))
int fioset_check_dev_tool(const char *sd_trigger)
{
    if (fioset_is_dev_enabled()) return 1;
    return is_file_exit(sd_trigger);
}

__attribute__((section(".text.fioabout_item_click")))
int fioabout_item_click(void *view, void *a1, void *a2)
{
    if (view && *(int *)((u8 *)view + 132) == 1) {
        u64 now = lg_os_ticks_64bit();
        u64 prev = *(volatile u64 *)ADDR_DEV_TAP_MS;
        u32 cnt = *(volatile u32 *)ADDR_DEV_TAP_COUNT;
        if (prev == 0ULL || (now - prev) > 2500ULL) {
            cnt = 1u;
        } else {
            cnt++;
        }
        *(volatile u64 *)ADDR_DEV_TAP_MS = now;
        if (cnt >= 7u) {
            *(volatile u32 *)ADDR_DEV_TAP_COUNT = 0u;
            *(volatile u64 *)ADDR_DEV_TAP_MS = 0ULL;
            u32 next_cfg = fioset_is_dev_enabled() ? 1u : 2u;
            *(volatile u32 *)ADDR_DEV_TOOL_CFG = next_cfg;
            char p[32];
            fioset_get_dev_cfg_path(p);
            fioshuf_save_u32_file(p, next_cfg);
            char *fw_str = *(char * volatile *)0x00af21d4u;
            if (fw_str) fiolock_about_fw(fw_str);
            void *priv = *(void **)((u8 *)view + 128);
            if (priv) *(int *)((u8 *)priv + 4) = 0;
            *(int *)((u8 *)view + 140) = 1;
            refresh_screen();
        } else {
            *(volatile u32 *)ADDR_DEV_TAP_COUNT = cnt;
        }
        return 0;
    }
    return about_item_click_orig(view, a1, a2);
}

/* ============================================================================
 * ROUND 98 (v1.3.0-beta.1): Offline Scrobbler
 *   - Writes standard Last.fm Audioscrobbler v1.1 log: /mnt/sd_0/.scrobbler.log
 *   - Writes ListenBrainz JSONL log:                  /mnt/sd_0/.encore_listens.jsonl
 *   - Rule: track duration >= 30 s, played >= 50% OR >= 240 s
 *   - Runs on a lightweight 2000 ms background timer (works screen on/off/locked)
 *   - Zero malloc, zero LockDC, zero .rodata relocs, immediate open->append->close
 * ============================================================================ */
#define ADDR_SCRB_TIMER      0x00b29c00u  /* u32 timer_service handle */
#define ADDR_SCRB_LAST_KEY   0x00b29c04u  /* u32 active track hash */
#define ADDR_SCRB_ACCUM_MS   0x00b29c08u  /* u32 accumulated played ms */
#define ADDR_SCRB_LAST_TICK  0x00b29c10u  /* u64 monotonic ms of last poll */
#define ADDR_SCRB_START_TS   0x00b29c18u  /* u32 unix epoch seconds at start */
#define ADDR_SCRB_DONE       0x00b29c1cu  /* u32 1=already scrobbled this play */

#define SCRB_O_WRONLY_CREAT_APPEND 0x0109 /* MIPS: O_WRONLY(1)|O_APPEND(8)|O_CREAT(0x100) */
extern int time_fn(int *t);

static u32 scrb_hash_str(const char *s)
{
    u32 h = 2166136261u;
    if (!s) return h;
    int i;
    for (i = 0; i < 160 && s[i]; i++) {
        h = (h ^ (u8)s[i]) * 16777619u;
    }
    return h;
}

static int scrb_append_char(char *dst, int pos, int cap, char c)
{
    if (pos + 1 < cap) dst[pos++] = c;
    return pos;
}

static int scrb_append_raw(char *dst, int pos, int cap, const char *s)
{
    if (!s) return pos;
    while (*s && pos + 1 < cap) {
        dst[pos++] = *s++;
    }
    return pos;
}

static int scrb_append_tsv(char *dst, int pos, int cap, const char *s)
{
    if (!s) return pos;
    int i;
    for (i = 0; i < 180 && s[i] && pos + 1 < cap; i++) {
        u8 c = (u8)s[i];
        if (c == '\t' || c == '\r' || c == '\n') c = ' ';
        dst[pos++] = (char)c;
    }
    return pos;
}

static int scrb_append_json(char *dst, int pos, int cap, const char *s)
{
    if (!s) return pos;
    int i;
    for (i = 0; i < 180 && s[i] && pos + 2 < cap; i++) {
        u8 c = (u8)s[i];
        if (c == '"' || c == '\\') {
            dst[pos++] = '\\';
            dst[pos++] = (char)c;
        } else if (c >= 0x20u) {
            dst[pos++] = (char)c;
        }
    }
    return pos;
}

static int scrb_append_u32(char *dst, int pos, int cap, u32 v)
{
    char tmp[16];
    int n = 0;
    if (v == 0u) {
        return scrb_append_char(dst, pos, cap, '0');
    }
    while (v > 0u && n < 12) {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    }
    while (n > 0 && pos + 1 < cap) {
        dst[pos++] = tmp[--n];
    }
    return pos;
}

static void scrb_write_all(int fd, const char *buf, int len)
{
    int off = 0;
    while (off < len) {
        int w = write(fd, buf + off, (u32)(len - off));
        if (w <= 0) break;
        off += w;
    }
}

static void fioscrb_write_entry(const char *artist, const char *album, const char *title,
                                u32 dur_s, u32 start_ts)
{
    /* 1) Last.fm Audioscrobbler v1.1 log: /mnt/sd_0/.scrobbler.log */
    char tsv_path[28] = {
        '/','m','n','t','/','s','d','_','0','/',
        '.','s','c','r','o','b','b','l','e','r','.','l','o','g','\0'
    };
    int need_hdr = (access(tsv_path, 0) != 0);
    int fd = open64(tsv_path, SCRB_O_WRONLY_CREAT_APPEND, 0644);
    if (fd >= 0) {
        if (need_hdr) {
            char hdr[68] = {
                '#','A','U','D','I','O','S','C','R','O','B','B','L','E','R','/','1','.','1','\n',
                '#','T','Z','/','U','N','K','N','O','W','N','\n',
                '#','C','L','I','E','N','T','/','E','n','c','o','r','e',' ','M','3','P','r','o',' ','1','.','3','\n','\0'
            };
            int hlen = 0;
            while (hdr[hlen]) hlen++;
            scrb_write_all(fd, hdr, hlen);
        }
        char line[640];
        int p = 0;
        p = scrb_append_tsv(line, p, (int)sizeof(line), artist);
        p = scrb_append_char(line, p, (int)sizeof(line), '\t');
        p = scrb_append_tsv(line, p, (int)sizeof(line), album);
        p = scrb_append_char(line, p, (int)sizeof(line), '\t');
        p = scrb_append_tsv(line, p, (int)sizeof(line), title);
        p = scrb_append_char(line, p, (int)sizeof(line), '\t');
        p = scrb_append_char(line, p, (int)sizeof(line), '\t'); /* tracknum empty */
        p = scrb_append_u32(line, p, (int)sizeof(line), dur_s);
        p = scrb_append_char(line, p, (int)sizeof(line), '\t');
        p = scrb_append_char(line, p, (int)sizeof(line), 'L');  /* Listened */
        p = scrb_append_char(line, p, (int)sizeof(line), '\t');
        p = scrb_append_u32(line, p, (int)sizeof(line), start_ts);
        p = scrb_append_char(line, p, (int)sizeof(line), '\t'); /* mbid empty */
        p = scrb_append_char(line, p, (int)sizeof(line), '\n');
        scrb_write_all(fd, line, p);
        close(fd);
    }

    /* 2) ListenBrainz JSONL log: /mnt/sd_0/.encore_listens.jsonl */
    char jpath[36] = {
        '/','m','n','t','/','s','d','_','0','/',
        '.','e','n','c','o','r','e','_','l','i','s','t','e','n','s','.','j','s','o','n','l','\0'
    };
    int jfd = open64(jpath, SCRB_O_WRONLY_CREAT_APPEND, 0644);
    if (jfd >= 0) {
        char j[768];
        int p = 0;
        const char k1[16] = {'{','"','l','i','s','t','e','n','e','d','_','a','t','"',':','\0'};
        const char k2[36] = {',','"','t','r','a','c','k','_','m','e','t','a','d','a','t','a','"',':','{','"','a','r','t','i','s','t','_','n','a','m','e','"',':','"','\0'};
        const char k3[17] = {'"',',','"','t','r','a','c','k','_','n','a','m','e','"',':','"','\0'};
        const char k4[19] = {'"',',','"','r','e','l','e','a','s','e','_','n','a','m','e','"',':','"','\0'};
        const char k5[38] = {'"',',','"','a','d','d','i','t','i','o','n','a','l','_','i','n','f','o','"',':','{','"','d','u','r','a','t','i','o','n','_','m','s','"',':','\0'};
        const char k6[40] = {',','"','s','u','b','m','i','s','s','i','o','n','_','c','l','i','e','n','t','"',':','"','E','n','c','o','r','e',' ','M','3','P','r','o','"','}','}','}','\n','\0'};
        p = scrb_append_raw(j, p, (int)sizeof(j), k1);
        p = scrb_append_u32(j, p, (int)sizeof(j), start_ts);
        p = scrb_append_raw(j, p, (int)sizeof(j), k2);
        p = scrb_append_json(j, p, (int)sizeof(j), artist);
        p = scrb_append_raw(j, p, (int)sizeof(j), k3);
        p = scrb_append_json(j, p, (int)sizeof(j), title);
        p = scrb_append_raw(j, p, (int)sizeof(j), k4);
        p = scrb_append_json(j, p, (int)sizeof(j), album);
        p = scrb_append_raw(j, p, (int)sizeof(j), k5);
        p = scrb_append_u32(j, p, (int)sizeof(j), dur_s * 1000u);
        p = scrb_append_raw(j, p, (int)sizeof(j), k6);
        scrb_write_all(jfd, j, p);
        close(jfd);
    }
}

__attribute__((section(".text.fioscrb_tick")))
void fioscrb_tick(void *ctx)
{
    (void)ctx;
    u64 now_ms = lg_os_ticks_64bit();
    u64 prev_ms = *(volatile u64 *)ADDR_SCRB_LAST_TICK;
    *(volatile u64 *)ADDR_SCRB_LAST_TICK = now_ms;

    if (get_play_status() != 1) return; /* only accumulate while actively playing */

    u8 *info = (u8 *)get_playing_song_code_info();
    if (!info) return;

    u64 dur_ms_64 = *(volatile u64 *)(info + 8);
    if (dur_ms_64 < 30000ULL || dur_ms_64 > 86400000ULL) return;
    u32 dur_ms = (u32)dur_ms_64;
    u32 dur_s = div_u32(dur_ms, 1000u);

    const char *title = *(const char * volatile *)(info + 24);
    const char *path = *(const char * volatile *)(info + 0);
    if (!title || !title[0]) {
        title = path;
        if (title) {
            const char *p = title;
            while (*p) {
                if (*p == '/') title = p + 1;
                p++;
            }
        }
    }
    if (!title || !title[0]) return;

    const char *artist = *(const char * volatile *)(info + 28);
    char unk[15] = {'U','n','k','n','o','w','n',' ','A','r','t','i','s','t','\0'};
    if (!artist || !artist[0]) artist = unk;

    const char *album = *(const char * volatile *)(info + 32);
    char empty[2] = {'\0', '\0'};
    if (!album) album = empty;

    u32 key = scrb_hash_str(artist) ^ (scrb_hash_str(title) * 16777619u) ^ (dur_ms << 5);
    if (key == 0u) key = 1u;

    u32 last_key = *(volatile u32 *)ADDR_SCRB_LAST_KEY;
    u32 accum_ms = *(volatile u32 *)ADDR_SCRB_ACCUM_MS;
    u32 done = *(volatile u32 *)ADDR_SCRB_DONE;
    u32 start_ts = *(volatile u32 *)ADDR_SCRB_START_TS;

    if (key != last_key) {
        *(volatile u32 *)ADDR_SCRB_LAST_KEY = key;
        accum_ms = 0u;
        done = 0u;
        int tnow = time_fn((int *)0);
        start_ts = (tnow > 0) ? (u32)tnow : 0u;
        *(volatile u32 *)ADDR_SCRB_START_TS = start_ts;
    } else if (prev_ms != 0ULL && now_ms > prev_ms) {
        u64 dt = now_ms - prev_ms;
        if (dt > 5000ULL) dt = 2000ULL; /* guard against suspend/sleep jump */
        accum_ms += (u32)dt;
    }

    if (done && accum_ms >= dur_ms + 3000u) {
        /* Same track repeated past its duration -> start a new scrobble cycle */
        accum_ms = 0u;
        done = 0u;
        int tnow = time_fn((int *)0);
        start_ts = (tnow > 0) ? (u32)tnow : 0u;
        *(volatile u32 *)ADDR_SCRB_START_TS = start_ts;
    }

    u32 thresh_ms = dur_ms >> 1;
    if (thresh_ms > 240000u) thresh_ms = 240000u;

    if (!done && accum_ms >= thresh_ms) {
        done = 1u;
        fioscrb_write_entry(artist, album, title, dur_s, start_ts);
    }

    *(volatile u32 *)ADDR_SCRB_ACCUM_MS = accum_ms;
    *(volatile u32 *)ADDR_SCRB_DONE = done;
}

static void fioscrb_ensure_timer(void)
{
    if (*(volatile u32 *)ADDR_SCRB_TIMER != 0u) return;
    void *t = create_timer_service(2000, 0, (void *)0, fioscrb_tick);
    if (t) {
        set_exec_count(t, 0x7fffffff);
        start_new_job(t);
        *(volatile u32 *)ADDR_SCRB_TIMER = (u32)t;
    }
}

/* ============================================================================
 * ROUND 99 (v1.4.0-beta.1): Now Playing Lossy Bitrate (kbps)
 *   - Replaces meaningless "| 16 bit" with "| <N> kbps" for MP3/OGG/AAC
 *   - For MP3: reads MPEG frame header after ID3v2 (exact CBR kbps, zero
 *     cover-art bias; falls back to audio_bytes/(125*dur_s) for VBR "Xing")
 *   - Leaves FLAC / WAV / APE / AIFF / DSD / ALAC 100% untouched
 *   - Hooked at 0x0058b5b8 (jal text_view_set_text in update_play_code_info)
 * ============================================================================ */
extern long long lseek64(int fd, long long offset, int whence);

static u32 fionp_calc_lossy_kbps(const char *path, u32 codec, u32 dur_s)
{
    if (!path || !path[0]) return 0u;
    int fd = open64(path, 0 /* O_RDONLY */);
    if (fd < 0) return 0u;

    long long fsize_ll = lseek64(fd, 0LL, 2 /* SEEK_END */);
    u32 fsize = (fsize_ll > 0LL && fsize_ll < 0x7fffffffLL) ? (u32)fsize_ll : 0u;
    lseek64(fd, 0LL, 0 /* SEEK_SET */);

    u8 hdr[10];
    int n = read(fd, hdr, 10u);
    u32 skip = 0u;
    if (n == 10 && hdr[0] == 'I' && hdr[1] == 'D' && hdr[2] == '3') {
        skip = 10u + (((u32)(hdr[6] & 0x7fu) << 21) |
                      ((u32)(hdr[7] & 0x7fu) << 14) |
                      ((u32)(hdr[8] & 0x7fu) << 7) |
                      ((u32)(hdr[9] & 0x7fu)));
        if (fsize > 0u && skip >= fsize) skip = 0u;
    }

    u32 cbr_kbps = 0u;
    int is_vbr = 0;

    if (codec == 1u /* MP3 */) {
        lseek64(fd, (long long)skip, 0 /* SEEK_SET */);
        u8 buf[256];
        int got = read(fd, buf, 256u);
        int i;
        for (i = 0; i + 4 <= got; i++) {
            if (buf[i] == 0xffu && (buf[i + 1] & 0xe0u) == 0xe0u) {
                u32 ver = (buf[i + 1] >> 3) & 3u;   /* 3=MPEG1, 2=MPEG2, 0=MPEG2.5 */
                u32 lay = (buf[i + 1] >> 1) & 3u;   /* 1=Layer III */
                u32 br_idx = (buf[i + 2] >> 4) & 0xfu;
                u32 sr_idx = (buf[i + 2] >> 2) & 3u;
                if (ver != 1u && lay == 1u && br_idx >= 1u && br_idx <= 14u && sr_idx != 3u) {
                    static const u16 t_m1[16] = {
                        0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0
                    };
                    static const u16 t_m2[16] = {
                        0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0
                    };
                    cbr_kbps = (ver == 3u) ? (u32)t_m1[br_idx] : (u32)t_m2[br_idx];
                    /* Check for VBR "Xing" marker shortly after frame header */
                    int k;
                    for (k = i + 4; k + 4 <= got && k < i + 48; k++) {
                        if (buf[k] == 'X' && buf[k + 1] == 'i' && buf[k + 2] == 'n' && buf[k + 3] == 'g') {
                            is_vbr = 1;
                            break;
                        }
                    }
                    break;
                }
            }
        }
    }
    close(fd);

    if (cbr_kbps > 0u && !is_vbr) {
        return cbr_kbps;
    }
    if (dur_s > 0u && fsize > skip) {
        u32 audio_bytes = fsize - skip;
        u32 avg = div_u32(div_u32(audio_bytes, 125u), dur_s);
        if (avg >= 8u && avg <= 1500u) return avg;
    }
    return cbr_kbps;
}

__attribute__((section(".text.fionp_set_audio_info_text")))
void fionp_set_audio_info_text(void *tv, const char *orig_text)
{
    if (!orig_text) {
        text_view_set_text(tv, orig_text);
        return;
    }
    u8 *info = (u8 *)get_playing_song_code_info();
    if (!info) {
        text_view_set_text(tv, orig_text);
        return;
    }
    u32 codec = *(volatile u32 *)(info + 284);
    if (codec != 1u && codec != 10u && codec != 11u) {
        text_view_set_text(tv, orig_text);
        return;
    }

    const char *path = *(const char * volatile *)(info + 0);
    u64 dur_ms = *(volatile u64 *)(info + 8);
    u32 dur_s = (dur_ms >= 1000ULL && dur_ms < 86400000ULL) ? div_u32((u32)dur_ms, 1000u) : 0u;
    u32 kbps = fionp_calc_lossy_kbps(path, codec, dur_s);
    if (kbps == 0u) {
        text_view_set_text(tv, orig_text);
        return;
    }

    /* Keep prefix up to 2nd '|' (e.g. "MP3 | 44.1 kHz | ") and replace "16 bit" with "<N> kbps" */
    char out[64];
    int p = 0;
    int pipes = 0;
    int i;
    for (i = 0; orig_text[i] && p < 44; i++) {
        char c = orig_text[i];
        out[p++] = c;
        if (c == '|') {
            pipes++;
            if (pipes == 2) {
                if (orig_text[i + 1] == ' ') out[p++] = ' ';
                break;
            }
        }
    }
    if (pipes < 2) {
        text_view_set_text(tv, orig_text);
        return;
    }
    p = scrb_append_u32(out, p, (int)sizeof(out), kbps);
    char sfx[6] = { ' ', 'k', 'b', 'p', 's', '\0' };
    p = scrb_append_raw(out, p, (int)sizeof(out), sfx);
    out[p] = '\0';
    text_view_set_text(tv, out);
}

/* ============================================================================
 * ROUND 103 (v1.4.0-beta.5): Clean Home Grid "Recent Albums" (Last 10 Added)
 *   Built directly on top of validated v1.4.0-beta.1 (99_encore_mod.c), with
 *   NO incremental scan hooks (stock scanner 100% untouched).
 * ============================================================================ */
#define ADDR_RECENT_ALBUMS_MODE 0x00b29c38u  /* u32 1=Recent Albums active */

extern void show_album_win_ex(void *a0, void *a1, void *a2, void *a3);
extern void unload_bmp(void *bmp);

__attribute__((section(".text.fiorecent_albums_onclick")))
int fiorecent_albums_onclick(void)
{
    *(volatile u32 *)ADDR_RECENT_ALBUMS_MODE = 1u;
    show_album_win_ex((void *)1, (void *)0, (void *)0, (void *)0);
    return 1;
}

__attribute__((section(".text.fiorecent_exec_name_sql")))
int fiorecent_exec_name_sql(const char *sql, void *cb, void *arg)
{
    if (*(volatile u32 *)ADDR_RECENT_ALBUMS_MODE) {
        char rsql[] = {
            's','e','l','e','c','t',' ','A','L','B','U','M',' ',
            'f','r','o','m',' ','S','O','N','G',' ',
            'w','h','e','r','e',' ','A','L','B','U','M',' ','i','s',' ','n','o','t',' ','n','u','l','l',' ',
            'a','n','d',' ','A','L','B','U','M','!','=','\'','\'',' ',
            'g','r','o','u','p',' ','b','y',' ','A','L','B','U','M',' ',
            'o','r','d','e','r',' ','b','y',' ','M','A','X','(','A','D','D','_','T','I','M','E',')',' ',
            'D','E','S','C',',',' ','M','A','X','(','I','D',')',' ',
            'D','E','S','C',' ','l','i','m','i','t',' ','1','0','\0'
        };
        return ExecSql(rsql, cb, arg);
    }
    return ExecSql(sql, cb, arg);
}

__attribute__((section(".text.fiorecent_exec_code_sql")))
int fiorecent_exec_code_sql(const char *sql, void *cb, void *arg)
{
    if (*(volatile u32 *)ADDR_RECENT_ALBUMS_MODE) {
        char rsql[] = {
            's','e','l','e','c','t',' ','A','L','B','U','M','_','C','O','D','E',' ',
            'f','r','o','m',' ','S','O','N','G',' ',
            'w','h','e','r','e',' ','A','L','B','U','M',' ','i','s',' ','n','o','t',' ','n','u','l','l',' ',
            'a','n','d',' ','A','L','B','U','M','!','=','\'','\'',' ',
            'g','r','o','u','p',' ','b','y',' ','A','L','B','U','M',' ',
            'o','r','d','e','r',' ','b','y',' ','M','A','X','(','A','D','D','_','T','I','M','E',')',' ',
            'D','E','S','C',',',' ','M','A','X','(','I','D',')',' ',
            'D','E','S','C',' ','l','i','m','i','t',' ','1','0','\0'
        };
        return ExecSql(rsql, cb, arg);
    }
    return ExecSql(sql, cb, arg);
}

__attribute__((section(".text.fiorecent_album_destroy_hook")))
void fiorecent_album_destroy_hook(void *bmp)
{
    *(volatile u32 *)ADDR_RECENT_ALBUMS_MODE = 0u;
    unload_bmp(bmp);
}

__attribute__((section(".text.fiorecent_album_title_hook")))
const char *fiorecent_album_title_hook(const char *file, const char *key)
{
    if (*(volatile u32 *)ADDR_RECENT_ALBUMS_MODE) {
        char f[5] = { 'h','o','m','e','\0' };
        char k[11] = { 'c','a','l','c','u','l','a','t','o','r','\0' };
        return get_text(f, k);
    }
    return get_text(file, key);
}

/* ============================================================================
 * ROUND 106 (v1.4.0-beta.7): Hardened Incremental / Delta Media Library Scan
 *   - Built directly on validated v1.4.0-beta.6 (105_encore_mod.c) with
 *     Recent Albums + MP3 kbps intact and packed with fakeroot + -c 2048.
 *   - Safety fix: only paths under /mnt/sd_0/ increment skipped/added counters,
 *     so internal /data/userfs/song/Epic Trailer Theme.flac can never unlock
 *     pruning when the microSD card is unmounted or unreadable.
 *   - Zero .rodata literals (all SQL strings built on the stack with unsized []).
 * ============================================================================ */
#define ADDR_INC_ACTIVE      0x00b29c20u  /* u32 1=incremental snapshot active */
#define ADDR_INC_TABLE       0x00b29c24u  /* u32 IncEntry* heap table */
#define ADDR_INC_CAP         0x00b29c28u  /* u32 power-of-two slot capacity */
#define ADDR_INC_COUNT       0x00b29c2cu  /* u32 number of indexed entries */
#define ADDR_INC_SKIPPED     0x00b29c30u  /* u32 existing /mnt/sd_0/ files skipped */
#define ADDR_INC_ADDED       0x00b29c34u  /* u32 new /mnt/sd_0/ files queued */
#define ADDR_SCAN_CANCEL_FL  0x00af1494u  /* signed char global cancel flag */
#define ADDR_SQLITE_DB_PTR   0x00af0f10u  /* sqlite3 ** global handle pointer */

#define INC_INIT_CAP         1024u        /* 16 KB initial hash table */
#define INC_MAX_CAP          131072u      /* 2 MB max hash table (~78k tracks) */

typedef struct {
    u32 h1;    /* FNV-1a 32-bit (never 0; 0 = empty slot) */
    u32 h2;    /* DJB2-xor 32-bit */
    int id;    /* SONG.ID */
    u32 seen;  /* 1 if seen during scanFile walk */
} IncEntry;

extern int   CheckTableExist(const char *name);
extern void  get_db(void);
extern void  release_db(void);
extern int   delete_all_song(void);
extern int   CreateSongTb(void);
extern int   addToFileQ(void *scanner, char *path);
extern void  parser_cue_file(void *scanner);
extern int   Count(void);
extern void *calloc(u32 nmemb, u32 size);
extern int   pthread_create(void *thread, const void *attr, void *(*start)(void *), void *arg);
extern int   sqlite3_prepare_v2(void *db, const char *sql, int nbyte, void **stmt, const char **tail);
extern int   sqlite3_step(void *stmt);
extern int   sqlite3_finalize(void *stmt);
extern int   sqlite3_reset(void *stmt);
extern int   sqlite3_bind_int(void *stmt, int idx, int val);
extern int   sqlite3_column_int(void *stmt, int col);
extern const unsigned char *sqlite3_column_text(void *stmt, int col);
extern int   sqlite3_exec(void *db, const char *sql, void *cb, void *arg, char **errmsg);

static inline int inc_is_sd_path(const char *p)
{
    return (p && p[0]=='/' && p[1]=='m' && p[2]=='n' && p[3]=='t' &&
            p[4]=='/' && p[5]=='s' && p[6]=='d' && p[7]=='_' &&
            p[8]=='0' && p[9]=='/');
}

static inline void inc_hash_path(const char *s, u32 *out_h1, u32 *out_h2)
{
    u32 h1 = 2166136261u;
    u32 h2 = 5381u;
    while (*s) {
        u32 c = (u32)(unsigned char)(*s++);
        h1 ^= c;
        h1 *= 16777619u;
        h2 = ((h2 << 5) + h2) ^ c;
    }
    if (h1 == 0u) h1 = 1u;
    *out_h1 = h1;
    *out_h2 = h2;
}

static inline void *inc_get_sqlite_db(void)
{
    void **pp = *(void ***)ADDR_SQLITE_DB_PTR;
    return pp ? *pp : (void *)0;
}

static int inc_table_insert_raw(IncEntry *tbl, u32 cap, u32 h1, u32 h2, int id, u32 seen)
{
    u32 mask = cap - 1u;
    u32 step = (h2 << 1) | 1u;
    u32 idx = h1 & mask;
    for (u32 i = 0; i < cap; i++) {
        if (tbl[idx].h1 == 0u) {
            tbl[idx].h1 = h1;
            tbl[idx].h2 = h2;
            tbl[idx].id = id;
            tbl[idx].seen = seen;
            return 1;
        }
        if (tbl[idx].h1 == h1 && tbl[idx].h2 == h2) {
            return 0;
        }
        idx = (idx + step) & mask;
    }
    return 0;
}

static IncEntry *inc_table_find(IncEntry *tbl, u32 cap, u32 h1, u32 h2)
{
    u32 mask = cap - 1u;
    u32 step = (h2 << 1) | 1u;
    u32 idx = h1 & mask;
    for (u32 i = 0; i < cap; i++) {
        if (tbl[idx].h1 == 0u) return (IncEntry *)0;
        if (tbl[idx].h1 == h1 && tbl[idx].h2 == h2) return &tbl[idx];
        idx = (idx + step) & mask;
    }
    return (IncEntry *)0;
}

static int inc_table_grow(IncEntry **ptbl, u32 *pcap)
{
    u32 old_cap = *pcap;
    u32 new_cap = old_cap << 1;
    if (new_cap > INC_MAX_CAP) return 0;
    IncEntry *nt = (IncEntry *)calloc(new_cap, (u32)sizeof(IncEntry));
    if (!nt) return 0;
    IncEntry *ot = *ptbl;
    for (u32 i = 0; i < old_cap; i++) {
        if (ot[i].h1 != 0u) {
            inc_table_insert_raw(nt, new_cap, ot[i].h1, ot[i].h2, ot[i].id, ot[i].seen);
        }
    }
    free(ot);
    *ptbl = nt;
    *pcap = new_cap;
    return 1;
}

static void inc_reset_state(void)
{
    IncEntry *tbl = (IncEntry *)(*(volatile u32 *)ADDR_INC_TABLE);
    if (tbl) free(tbl);
    *(volatile u32 *)ADDR_INC_TABLE = 0u;
    *(volatile u32 *)ADDR_INC_CAP = 0u;
    *(volatile u32 *)ADDR_INC_COUNT = 0u;
    *(volatile u32 *)ADDR_INC_SKIPPED = 0u;
    *(volatile u32 *)ADDR_INC_ADDED = 0u;
    *(volatile u32 *)ADDR_INC_ACTIVE = 0u;
}

static void inc_begin_snapshot(void)
{
    inc_reset_state();
    char tbl_name[] = { 'S', 'O', 'N', 'G', '\0' };
    if (!CheckTableExist(tbl_name)) return;

    u32 cap = INC_INIT_CAP;
    IncEntry *tbl = (IncEntry *)calloc(cap, (u32)sizeof(IncEntry));
    if (!tbl) return;

    get_db();
    void *db = inc_get_sqlite_db();
    if (!db) {
        release_db();
        free(tbl);
        return;
    }

    char sql[] = {
        'S','E','L','E','C','T',' ','I','D',',',' ','P','A','T','H',' ',
        'F','R','O','M',' ','S','O','N','G',' ','W','H','E','R','E',' ',
        'I','F','N','U','L','L','(','I','S','_','C','U','E',',','0',')','=','0',' ',
        'A','N','D',' ',
        'I','F','N','U','L','L','(','I','S','_','I','S','O',',','0',')','=','0','\0'
    };
    void *stmt = (void *)0;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, (const char **)0);
    if (rc != 0 || !stmt) {
        if (stmt) sqlite3_finalize(stmt);
        release_db();
        free(tbl);
        return;
    }

    u32 count = 0u;
    int ok = 1;
    while (sqlite3_step(stmt) == 100) { /* SQLITE_ROW == 100 */
        int id = sqlite3_column_int(stmt, 0);
        const char *path = (const char *)sqlite3_column_text(stmt, 1);
        if (!path || !path[0]) continue;
        if (count * 10u >= cap * 6u) {
            if (!inc_table_grow(&tbl, &cap)) {
                ok = 0;
                break;
            }
        }
        u32 h1 = 0u, h2 = 0u;
        inc_hash_path(path, &h1, &h2);
        if (inc_table_insert_raw(tbl, cap, h1, h2, id, 0u)) {
            count++;
        }
    }
    sqlite3_finalize(stmt);
    release_db();

    if (!ok || count == 0u) {
        free(tbl);
        return;
    }

    *(volatile u32 *)ADDR_INC_TABLE = (u32)tbl;
    *(volatile u32 *)ADDR_INC_CAP = cap;
    *(volatile u32 *)ADDR_INC_COUNT = count;
    *(volatile u32 *)ADDR_INC_SKIPPED = 0u;
    *(volatile u32 *)ADDR_INC_ADDED = 0u;
    __sync_synchronize();
    *(volatile u32 *)ADDR_INC_ACTIVE = 1u;
}

__attribute__((section(".text.fioinc_pthread_create_scan_hook")))
int fioinc_pthread_create_scan_hook(void *thread, const void *attr,
                                    void *(*start)(void *), void *arg)
{
    inc_begin_snapshot();
    return pthread_create(thread, attr, start, arg);
}

__attribute__((section(".text.fioinc_maybe_delete_all_song")))
int fioinc_maybe_delete_all_song(void)
{
    if (*(volatile u32 *)ADDR_INC_ACTIVE) return 0;
    return delete_all_song();
}

__attribute__((section(".text.fioinc_maybe_create_song_tb")))
int fioinc_maybe_create_song_tb(void)
{
    if (*(volatile u32 *)ADDR_INC_ACTIVE) return 0;
    return CreateSongTb();
}

__attribute__((section(".text.fioinc_add_to_fileq_hook")))
int fioinc_add_to_fileq_hook(void *scanner, char *path)
{
    if (*(volatile u32 *)ADDR_INC_ACTIVE && path) {
        int is_sd = inc_is_sd_path(path);
        IncEntry *tbl = (IncEntry *)(*(volatile u32 *)ADDR_INC_TABLE);
        u32 cap = *(volatile u32 *)ADDR_INC_CAP;
        if (tbl && cap > 0u) {
            u32 h1 = 0u, h2 = 0u;
            inc_hash_path(path, &h1, &h2);
            IncEntry *e = inc_table_find(tbl, cap, h1, h2);
            if (e) {
                e->seen = 1u;
                if (is_sd) {
                    *(volatile u32 *)ADDR_INC_SKIPPED = *(volatile u32 *)ADDR_INC_SKIPPED + 1u;
                }
                free(path);
                return 0;
            }
        }
        if (is_sd) {
            *(volatile u32 *)ADDR_INC_ADDED = *(volatile u32 *)ADDR_INC_ADDED + 1u;
        }
    }
    return addToFileQ(scanner, path);
}

__attribute__((section(".text.fioinc_parser_cue_hook")))
void fioinc_parser_cue_hook(void *scanner)
{
    if (*(volatile u32 *)ADDR_INC_ACTIVE) {
        int canceled = *(volatile signed char *)ADDR_SCAN_CANCEL_FL;
        u32 skipped = *(volatile u32 *)ADDR_INC_SKIPPED;
        u32 added = *(volatile u32 *)ADDR_INC_ADDED;
        if (!canceled && (skipped > 0u || added > 0u)) {
            get_db();
            void *db = inc_get_sqlite_db();
            if (db) {
                char del_sql[] = {
                    'D','E','L','E','T','E',' ','F','R','O','M',' ','S','O','N','G',' ',
                    'W','H','E','R','E',' ',
                    'I','F','N','U','L','L','(','I','S','_','C','U','E',',','0',')','!','=','0',' ',
                    'O','R',' ',
                    'I','F','N','U','L','L','(','I','S','_','I','S','O',',','0',')','!','=','0','\0'
                };
                sqlite3_exec(db, del_sql, (void *)0, (void *)0, (char **)0);
            }
            release_db();
        }
    }
    parser_cue_file(scanner);
}

__attribute__((section(".text.fioinc_finish_and_count")))
int fioinc_finish_and_count(void)
{
    if (*(volatile u32 *)ADDR_INC_ACTIVE) {
        int canceled = *(volatile signed char *)ADDR_SCAN_CANCEL_FL;
        u32 skipped = *(volatile u32 *)ADDR_INC_SKIPPED;
        u32 added = *(volatile u32 *)ADDR_INC_ADDED;
        IncEntry *tbl = (IncEntry *)(*(volatile u32 *)ADDR_INC_TABLE);
        u32 cap = *(volatile u32 *)ADDR_INC_CAP;

        if (!canceled && tbl && cap > 0u && (skipped > 0u || added > 0u)) {
            u32 to_del = 0u;
            for (u32 i = 0; i < cap; i++) {
                if (tbl[i].h1 != 0u && tbl[i].seen == 0u) to_del++;
            }
            if (to_del > 0u) {
                get_db();
                void *db = inc_get_sqlite_db();
                if (db) {
                    char sql_begin[] = { 'B','E','G','I','N',';','\0' };
                    char sql_commit[] = { 'C','O','M','M','I','T',';','\0' };
                    char sql_del[] = {
                        'D','E','L','E','T','E',' ','F','R','O','M',' ','S','O','N','G',' ',
                        'W','H','E','R','E',' ','I','D','=','?','\0'
                    };
                    sqlite3_exec(db, sql_begin, (void *)0, (void *)0, (char **)0);
                    void *stmt = (void *)0;
                    if (sqlite3_prepare_v2(db, sql_del, -1, &stmt, (const char **)0) == 0 && stmt) {
                        for (u32 i = 0; i < cap; i++) {
                            if (tbl[i].h1 != 0u && tbl[i].seen == 0u) {
                                sqlite3_reset(stmt);
                                sqlite3_bind_int(stmt, 1, tbl[i].id);
                                sqlite3_step(stmt);
                            }
                        }
                        sqlite3_finalize(stmt);
                    }
                    sqlite3_exec(db, sql_commit, (void *)0, (void *)0, (char **)0);
                }
                release_db();
            }
        }
        inc_reset_state();
    }
    return Count();
}

/* ============================================================================
 * ROUND 107 (v1.4.0-beta.8): 1% Battery Percentage Readout (AXP192 mV Curve)
 *   - Stock kernel exports real battery voltage in mV at:
 *       /sys/class/power_supply/battery/voltage_now  (e.g. "4209")
 *       /sys/class/power_supply/usb/online           ("0" or "1")
 *     while capacity is quantized to 0..5.
 *   - Hooks get_current_battery_text() call sites (0x0066757c, 0x0066f85c) to
 *     display smoothed 1%-step percentage via 11-point 1S Li-ion OCV curve.
 *   - 5 s cache, integer-only, zero malloc, zero float, zero .rodata literals.
 *   - Monotonic anti-bounce guard: only decreases on battery, only increases
 *     while USB charging; falls back to level*20 if sysfs is unavailable.
 * ============================================================================ */
#define ADDR_BAT_LAST_MS    0x00b29c40u  /* u64 monotonic ms of last sysfs read */
#define ADDR_BAT_EMA_MV     0x00b29c48u  /* u32 EMA-smoothed battery mV */
#define ADDR_BAT_LAST_PCT   0x00b29c4cu  /* u32 last displayed percent (0..100) */
#define ADDR_BAT_INIT       0x00b29c50u  /* u32 1=cache initialized */
#define ADDR_BAT_LAST_USB   0x00b29c54u  /* u32 last usb/online state (0 or 1) */

static int bat_read_sysfs_int(const char *path, int *out_val)
{
    int fd = open64(path, 0 /* O_RDONLY */, 0);
    if (fd < 0) return 0;
    char buf[16];
    int n = (int)read(fd, buf, 15);
    close(fd);
    if (n <= 0) return 0;
    buf[n] = '\0';

    int i = 0;
    while (i < n && (buf[i] == ' ' || buf[i] == '\t' || buf[i] == '\n' || buf[i] == '\r')) i++;
    int neg = 0;
    if (i < n && buf[i] == '-') { neg = 1; i++; }
    int val = 0;
    int digits = 0;
    while (i < n && buf[i] >= '0' && buf[i] <= '9') {
        val = val * 10 + (buf[i] - '0');
        digits++;
        i++;
    }
    if (digits == 0) return 0;
    *out_val = neg ? -val : val;
    return 1;
}

static int bat_mv_to_pct(int mv)
{
    /* 11-point 1S Li-ion OCV curve: 0%, 10%, ..., 100% */
    const int mv_tbl[11] = { 3400, 3580, 3680, 3740, 3790, 3830, 3880, 3950, 4020, 4090, 4180 };
    if (mv <= mv_tbl[0]) return 0;
    if (mv >= mv_tbl[10]) return 100;
    for (int i = 0; i < 10; i++) {
        if (mv <= mv_tbl[i + 1]) {
            int span = mv_tbl[i + 1] - mv_tbl[i];
            int diff = mv - mv_tbl[i];
            return i * 10 + (diff * 10) / span;
        }
    }
    return 100;
}

__attribute__((section(".text.fiobat_set_text_hook")))
void fiobat_set_text_hook(int level, void *tv, int flag)
{
    (void)flag;
    if (!tv) return;
    void (*set_text)(void *, const char *) = *(void (**)(void *, const char *))tv;
    if (!set_text) return;

    u64 now_ms = lg_os_ticks_64bit();
    u32 init = *(volatile u32 *)ADDR_BAT_INIT;
    u64 last_ms = *(volatile u64 *)ADDR_BAT_LAST_MS;
    int pct = 0;

    if (!init || (now_ms - last_ms) >= 5000ULL) {
        char p_volt[] = {
            '/','s','y','s','/','c','l','a','s','s','/',
            'p','o','w','e','r','_','s','u','p','p','l','y','/',
            'b','a','t','t','e','r','y','/',
            'v','o','l','t','a','g','e','_','n','o','w','\0'
        };
        char p_usb[] = {
            '/','s','y','s','/','c','l','a','s','s','/',
            'p','o','w','e','r','_','s','u','p','p','l','y','/',
            'u','s','b','/','o','n','l','i','n','e','\0'
        };
        int mv = 0;
        int usb = 0;
        int got_mv = bat_read_sysfs_int(p_volt, &mv);
        (void)bat_read_sysfs_int(p_usb, &usb);
        usb = (usb != 0) ? 1 : 0;

        if (got_mv && mv >= 2800 && mv <= 4600) {
            int eff_mv = mv;
            /* Light compensation for charger voltage rise while plugged in */
            if (usb) eff_mv -= 60;

            u32 prev_usb = *(volatile u32 *)ADDR_BAT_LAST_USB;
            u32 ema = *(volatile u32 *)ADDR_BAT_EMA_MV;
            if (!init || prev_usb != (u32)usb) {
                ema = (u32)eff_mv;
            } else {
                ema = (ema * 3u + (u32)eff_mv) >> 2;
            }
            pct = bat_mv_to_pct((int)ema);

            /* Monotonic anti-bounce guard */
            if (init && prev_usb == (u32)usb) {
                int last_pct = (int)(*(volatile u32 *)ADDR_BAT_LAST_PCT);
                if (!usb && pct > last_pct) pct = last_pct;
                if (usb && pct < last_pct) pct = last_pct;
            }
            /* Treat kernel full bucket (5) at >= 4180 mV raw while charging as 100% */
            if (usb && level >= 5 && mv >= 4180) pct = 100;

            *(volatile u32 *)ADDR_BAT_EMA_MV = ema;
            *(volatile u32 *)ADDR_BAT_LAST_PCT = (u32)pct;
            *(volatile u32 *)ADDR_BAT_LAST_USB = (u32)usb;
            *(volatile u64 *)ADDR_BAT_LAST_MS = now_ms;
            *(volatile u32 *)ADDR_BAT_INIT = 1u;
        } else {
            /* Safe fallback to stock 20% bucket */
            int fb = level;
            if (fb < 0) fb = 0;
            if (fb > 5) fb = 5;
            pct = fb * 20;
            *(volatile u32 *)ADDR_BAT_LAST_PCT = (u32)pct;
            *(volatile u64 *)ADDR_BAT_LAST_MS = now_ms;
            *(volatile u32 *)ADDR_BAT_INIT = 1u;
        }
    } else {
        pct = (int)(*(volatile u32 *)ADDR_BAT_LAST_PCT);
    }

    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    char out[12];
    int p = 0;
    if (pct >= 100) {
        out[p++] = '1'; out[p++] = '0'; out[p++] = '0';
    } else if (pct >= 10) {
        out[p++] = (char)('0' + (pct / 10));
        out[p++] = (char)('0' + (pct % 10));
    } else {
        out[p++] = (char)('0' + pct);
    }
    out[p++] = '%';
    /* Trailing spaces erase wider previous text (e.g. "100%" -> "99%") */
    while (p < 8) out[p++] = ' ';
    out[p] = '\0';
    set_text(tv, out);
}

/* ============================================================================
 * ROUND 108 (v1.4.0-beta.9): Safe Boot/Reload Volume Cap (max 20)
 *   - Hooks init_hardware() (0x004244d0, 0x00424504) and load_config_cb()
 *     (0x00434ab4, 0x00434ad0) so startup/config-reload volume never exceeds
 *     20 (prevents sudden volume=60 blasts after reboot or USB disconnect).
 *   - Users can still raise volume normally up to Max volume while listening.
 * ============================================================================ */
extern void set_virtual_vol(int vol);

__attribute__((section(".text.fiovol_safe_boot_vol")))
void fiovol_safe_boot_vol(int vol)
{
    if (vol > 20 || vol <= 0) vol = 20;
    set_virtual_vol(vol);
}
