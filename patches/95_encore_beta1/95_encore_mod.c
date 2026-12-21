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
    int ctype = get_cover_using_type();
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

__attribute__((section(".text.fiolock_mq_timer_cb")))
void fiolock_marquee_timer_cb(void *ctx)
{
    (void)ctx;
    u8 *view = (u8 *)*(volatile u32 *)ADDR_LS_VIEW_PTR;
    u8 *ls_data = (u8 *)*(volatile u32 *)ADDR_LS_DATA_PTR;
    if (!view || !ls_data) return;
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
    *(volatile u32 *)ADDR_LAST_IDLE = (u32)fiolock_is_idle();
    *(volatile u32 *)ADDR_LS_VIEW_PTR = (u32)view;
    *(volatile u32 *)ADDR_LS_DATA_PTR = (u32)ls_data;
    *(volatile u32 *)ADDR_MQ_ONLY_TEXT = 0u;
    *(volatile u32 *)ADDR_CARD_BG_VALID = 0u;

    init_theme_lock_screen();
    set_watcher_wait_for_cover();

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

extern void *fiolock_get_battery_view(void *root, int id);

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

        u32 sig = compute_cover_sig();
        u32 idle = (u32)fiolock_is_idle();
        volatile u32 *mq = (volatile u32 *)ADDR_MARQUEE_STATE;

        if (sig != *(volatile u32 *)ADDR_LAST_COV_SIG ||
            idle != *(volatile u32 *)ADDR_LAST_IDLE) {
            int i;
            for (i = 0; i < 8; i++) mq[i] = 0u;
            *(volatile u32 *)ADDR_LAST_COV_SIG = sig;
            *(volatile u32 *)ADDR_LAST_IDLE = idle;
            fiolock_get_battery_view(view, 1);
            *(int *)(view + 140) = 1;
            *(u32 *)(ls_data + 304) |= 0x3fu; /* Redraw ALL layers */
            refresh_screen();
        }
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

__attribute__((section(".text.fiolock_about_fw")))
void fiolock_about_fw(char *dst)
{
    dst[0]  = 'F'; dst[1]  = 'W'; dst[2]  = ' '; dst[3]  = '1';
    dst[4]  = '.'; dst[5]  = '2'; dst[6]  = '.'; dst[7]  = '0';
    dst[8]  = '-'; dst[9]  = 'b'; dst[10] = 'e'; dst[11] = 't';
    dst[12] = 'a'; dst[13] = '.'; dst[14] = '1'; dst[15] = '\0';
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

