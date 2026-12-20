#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

extern void *g_theme_slot;
extern void *call_via_real_hook(const char *title, void *lv, int has_side_back);

typedef int (*onclick_fn)(void *btn, int x, int y);

typedef struct {
    char pad_0[0x54];
    void *toolbar;
} FakeTheme;

typedef struct {
    char pad_0[0xd8];
    char shared_path[128]; /* Simula *(toolbar + 0xd8) compartilhado por _n e _p! */
} FakeToolbar;

typedef struct {
    char pad_0[0x58];
    onclick_fn on_click;     /* 0x58 */
    char pad_5c[0xb8 - 0x5c];
    void *parent;            /* 0xb8 */
    char pad_bc[0xf0 - 0xbc];
    int margin_right;        /* 0xf0 */
} FakeView;

typedef struct {
    char pad_0[0x44];
    void *ds;                /* 0x44 */
} FakeWrapper;

typedef struct {
    int *ids;                /* 0x00 */
    int pad_04;              /* 0x04 */
    const char *cate_name;   /* 0x08 */
    const char *cate_val;    /* 0x0c */
    const char *artist_name; /* 0x10 */
    const char *artist_val;  /* 0x14 */
    int sort_type;           /* 0x18 */
    int type_flag;           /* 0x1c */
    int count;               /* 0x20 */
} FakeDS;

/* Estado de captura dos stubs */
static FakeTheme g_fake_theme;
static FakeToolbar g_fake_toolbar;
static FakeView g_fake_btn, g_fake_rl, g_fake_ll;
static FakeWrapper g_fake_wrapper;
static FakeDS g_fake_ds;
static void *g_fake_win = (void *)0x12345678;
static void *g_fake_lv  = (void *)0x22334455;

static int g_init_tb_calls;
static int g_return_tb_on_init;
static int g_null_path_n, g_null_path_p, g_null_iv;
static int g_get_n_calls, g_get_p_calls, g_civ_calls, g_set_p_calls;
static char g_captured_civ_n[128];
static void *g_captured_civ_p;
static char g_captured_set_p[128];
static int g_set_p_order_ok;
static int g_seq;
static const char *g_tc_title;
static void *g_tc_lv;
static int g_tc_back;
static void *g_tc_right;
static void *g_ret_win = (void *)0x55aa55aa;

static void *g_ret_lv, *g_ret_wrapper, *g_ret_win_find;
static uint32_t g_rand_val;
static int g_block_calls, g_block_arg;
static void *g_block_win;
static int g_set_mode_calls, g_set_mode_arg;
static int g_play_calls;
static int g_play_id, g_play_is_artist;
static const char *g_play_a, *g_play_b, *g_play_c, *g_play_d;
static int g_seq_block, g_seq_mode, g_seq_play;

static void reset_state(void)
{
    memset(&g_fake_theme, 0, sizeof(g_fake_theme));
    memset(&g_fake_toolbar, 0, sizeof(g_fake_toolbar));
    memset(&g_fake_btn, 0, sizeof(g_fake_btn));
    memset(&g_fake_rl, 0, sizeof(g_fake_rl));
    memset(&g_fake_ll, 0, sizeof(g_fake_ll));
    memset(&g_fake_wrapper, 0, sizeof(g_fake_wrapper));
    memset(&g_fake_ds, 0, sizeof(g_fake_ds));

    g_theme_slot = &g_fake_theme;
    g_fake_theme.toolbar = &g_fake_toolbar;
    g_fake_btn.parent = &g_fake_rl;
    g_fake_rl.parent = &g_fake_ll;
    g_fake_wrapper.ds = &g_fake_ds;

    g_init_tb_calls = 0;
    g_return_tb_on_init = 0;
    g_null_path_n = 0;
    g_null_path_p = 0;
    g_null_iv = 0;
    g_get_n_calls = 0;
    g_get_p_calls = 0;
    g_civ_calls = 0;
    g_set_p_calls = 0;
    g_captured_civ_n[0] = 0;
    g_captured_civ_p = (void *)0xdeadbeef;
    g_captured_set_p[0] = 0;
    g_set_p_order_ok = 0;
    g_seq = 0;
    g_tc_title = NULL;
    g_tc_lv = NULL;
    g_tc_back = -1;
    g_tc_right = (void *)0xdeadbeef;

    g_ret_lv = g_fake_lv;
    g_ret_wrapper = &g_fake_wrapper;
    g_ret_win_find = g_fake_win;
    g_rand_val = 0;
    g_block_calls = 0;
    g_block_arg = -1;
    g_block_win = NULL;
    g_set_mode_calls = 0;
    g_set_mode_arg = -1;
    g_play_calls = 0;
    g_play_id = -1;
    g_play_is_artist = -1;
    g_play_a = g_play_b = g_play_c = g_play_d = NULL;
    g_seq_block = g_seq_mode = g_seq_play = 0;
}

void stub_init_theme_toolbar(void)
{
    g_init_tb_calls++;
    if (g_return_tb_on_init && g_theme_slot) {
        ((FakeTheme *)g_theme_slot)->toolbar = &g_fake_toolbar;
    }
}

const char *stub_get_toolbar_rand_n(void *tb)
{
    g_get_n_calls++;
    if (g_null_path_n || !tb) return NULL;
    strcpy(((FakeToolbar *)tb)->shared_path, "/theme1/topbar/btn_playview_meuns_random_n.png");
    return ((FakeToolbar *)tb)->shared_path;
}

const char *stub_get_toolbar_rand_p(void *tb)
{
    g_get_p_calls++;
    if (g_null_path_p || !tb) return NULL;
    /* Sobrescreve o MESMO buffer shared_path exatamente como o firmware real! */
    strcpy(((FakeToolbar *)tb)->shared_path, "/theme1/topbar/btn_playview_meuns_random_p.png");
    return ((FakeToolbar *)tb)->shared_path;
}

void *stub_create_image_view(const char *n, const char *p)
{
    g_civ_calls++;
    if (n) strncpy(g_captured_civ_n, n, sizeof(g_captured_civ_n) - 1);
    g_captured_civ_p = (void *)p;
    if (g_null_iv) return NULL;
    return &g_fake_btn;
}

void stub_iv_set_press_path(void *iv, const char *p)
{
    g_set_p_calls++;
    if (iv == &g_fake_btn && g_civ_calls == 1) g_set_p_order_ok = 1;
    if (p) strncpy(g_captured_set_p, p, sizeof(g_captured_set_p) - 1);
}

void *stub_create_tc_win_ex(const char *title, void *lv, int has_side_back, void *right_view)
{
    g_tc_title = title;
    g_tc_lv = lv;
    g_tc_back = has_side_back;
    g_tc_right = right_view;
    return g_ret_win;
}

void *stub_container_get_content(void *container_ll)
{
    if (container_ll != &g_fake_ll) return NULL;
    return g_ret_lv;
}

void *stub_fslv_get_data_set(void *lv)
{
    if (lv != g_fake_lv) return NULL;
    return g_ret_wrapper;
}

void *stub_find_win_by_id(int id)
{
    return (id == 4) ? g_ret_win_find : NULL;
}

void stub_window_block_msg(void *win, int block)
{
    g_block_calls++;
    g_block_win = win;
    g_block_arg = block;
    g_seq_block = ++g_seq;
}

void stub_set_play_mode(int mode)
{
    g_set_mode_calls++;
    g_set_mode_arg = mode;
    g_seq_mode = ++g_seq;
}

void stub_play_through_db(int id, const char *a, const char *b, const char *c, const char *d, int is_artist)
{
    g_play_calls++;
    g_play_id = id;
    g_play_a = a;
    g_play_b = b;
    g_play_c = c;
    g_play_d = d;
    g_play_is_artist = is_artist;
    g_seq_play = ++g_seq;
}

void stub_sqlite3_randomness(int n, void *buf)
{
    if (n == 4 && buf) {
        memcpy(buf, &g_rand_val, 4);
    }
}

#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FAIL [%s]: %s\n", name, msg); return 1; } \
} while (0)

static int pass_count = 0;

static int run_tests(void)
{
    const char *name;
    static int ids_20k[20000];
    int i;
    for (i = 0; i < 20000; i++) ids_20k[i] = 3694147 + i;

    /* 1. Criacao normal via hook real em 0x005dc36c + teste de NAO-aliasing */
    name = "T01_create_normal_no_aliasing";
    reset_state();
    void *w = call_via_real_hook("All Songs", g_fake_lv, 1);
    CHECK(w == g_ret_win, "return win");
    CHECK(g_init_tb_calls == 0, "no redundant init_theme_toolbar");
    CHECK(g_civ_calls == 1 && g_set_p_calls == 1, "civ=1 set_p=1");
    CHECK(strcmp(g_captured_civ_n, "/theme1/topbar/btn_playview_meuns_random_n.png") == 0, "normal path intact");
    CHECK(g_captured_civ_p == NULL, "press path passed as NULL to avoid aliasing");
    CHECK(strcmp(g_captured_set_p, "/theme1/topbar/btn_playview_meuns_random_p.png") == 0, "press path set separately");
    CHECK(g_set_p_order_ok == 1, "set_press_path called after create_image_view");
    CHECK(g_fake_btn.margin_right == 14, "margin_right == 14");
    CHECK((uintptr_t)g_fake_btn.on_click == 0x00ac8f14u, "on_click == 0x00ac8f14");
    CHECK(strcmp(g_tc_title, "All Songs") == 0 && g_tc_lv == g_fake_lv && g_tc_back == 1 && g_tc_right == &g_fake_btn, "create_tc_win_ex args");
    pass_count++;

    /* 2. toolbar == NULL -> fallback init_theme_toolbar() recupera */
    name = "T02_toolbar_null_fallback_ok";
    reset_state();
    g_fake_theme.toolbar = NULL;
    g_return_tb_on_init = 1;
    w = call_via_real_hook("Songs", g_fake_lv, 1);
    CHECK(w == g_ret_win && g_init_tb_calls == 1 && g_tc_right == &g_fake_btn, "fallback succeeded");
    pass_count++;

    /* 3. toolbar == NULL e init nao inicializa -> passa btn=NULL sem crash */
    name = "T03_toolbar_null_fallback_fail";
    reset_state();
    g_fake_theme.toolbar = NULL;
    g_return_tb_on_init = 0;
    w = call_via_real_hook("Songs", g_fake_lv, 1);
    CHECK(w == g_ret_win && g_init_tb_calls == 1 && g_tc_right == NULL && g_civ_calls == 0, "graceful NULL");
    pass_count++;

    /* 4. g_theme == NULL -> passa btn=NULL sem crash */
    name = "T04_g_theme_null";
    reset_state();
    g_theme_slot = NULL;
    w = call_via_real_hook("Songs", g_fake_lv, 1);
    CHECK(w == g_ret_win && g_tc_right == NULL && g_init_tb_calls == 0, "graceful NULL theme");
    pass_count++;

    /* 5. path_n == NULL */
    name = "T05_path_n_null";
    reset_state();
    g_null_path_n = 1;
    call_via_real_hook("Songs", g_fake_lv, 1);
    CHECK(g_tc_right == NULL && g_civ_calls == 0, "no button on null _n");
    pass_count++;

    /* 6. create_image_view retorna NULL */
    name = "T06_create_iv_null";
    reset_state();
    g_null_iv = 1;
    call_via_real_hook("Songs", g_fake_lv, 1);
    CHECK(g_tc_right == NULL && g_set_p_calls == 0, "no crash on iv NULL");
    pass_count++;

    /* 7. path_p == NULL -> botao ainda criado com _n e click funcional */
    name = "T07_path_p_null_still_works";
    reset_state();
    g_null_path_p = 1;
    call_via_real_hook("Songs", g_fake_lv, 1);
    CHECK(g_tc_right == &g_fake_btn && g_set_p_calls == 0 && g_fake_btn.margin_right == 14 && g_fake_btn.on_click != NULL, "configured without _p");
    pass_count++;

    /* Captura ponteiro real do handler */
    onclick_fn cb = g_fake_btn.on_click;

    /* 8. Guards de cadeia NULL no clique */
    name = "T08_click_null_guards";
    reset_state(); g_fake_btn.parent = NULL;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0 && g_block_calls == 0, "title_rl NULL");
    reset_state(); g_fake_rl.parent = NULL;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0, "container_ll NULL");
    reset_state(); g_ret_lv = NULL;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0, "lv NULL");
    reset_state(); g_ret_wrapper = NULL;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0, "wrapper NULL");
    reset_state(); g_fake_wrapper.ds = NULL;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0, "ds NULL");
    reset_state(); g_fake_ds.count = 0; g_fake_ds.ids = ids_20k;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0 && g_set_mode_calls == 0 && g_block_calls == 0, "count == 0");
    reset_state(); g_fake_ds.count = -5; g_fake_ds.ids = ids_20k;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0, "count < 0");
    reset_state(); g_fake_ds.count = 10; g_fake_ds.ids = NULL;
    CHECK(cb(&g_fake_btn, 5, 5) == 1 && g_play_calls == 0, "ids == NULL");
    pass_count++;

    /* 9. count == 1 (All Songs, type_flag == 0) */
    name = "T09_click_count_1_all_songs";
    reset_state();
    g_fake_ds.ids = ids_20k;
    g_fake_ds.count = 1;
    g_fake_ds.type_flag = 0;
    g_rand_val = 0x12345678u;
    CHECK(cb(&g_fake_btn, 10, 10) == 1, "ret 1");
    CHECK(g_block_calls == 1 && g_block_win == g_fake_win && g_block_arg == 1, "window_block_msg(win, 1)");
    CHECK(g_set_mode_calls == 1 && g_set_mode_arg == 4, "set_play_mode(4)");
    CHECK(g_play_calls == 1 && g_play_id == ids_20k[0], "ids[0]");
    CHECK(g_play_a == NULL && g_play_b == NULL && g_play_c == NULL && g_play_d == NULL && g_play_is_artist == 0, "all songs args");
    CHECK(g_seq_block < g_seq_mode && g_seq_mode < g_seq_play, "call order block < mode < play");
    pass_count++;

    /* 10. count == 20000, r == 0xffffffff (verifica divisao UNSIGNED sem indice negativo!) */
    name = "T10_click_20k_unsigned_div_max";
    reset_state();
    g_fake_ds.ids = ids_20k;
    g_fake_ds.count = 20000;
    g_rand_val = 0xffffffffu;
    CHECK(cb(&g_fake_btn, 0, 0) == 1, "ret 1");
    CHECK(g_play_calls == 1 && g_play_id == ids_20k[0xffffffffu % 20000u], "unsigned modulo exact");
    pass_count++;

    /* 11. count == 20000, Category (type_flag == 1) */
    name = "T11_click_category_scope";
    reset_state();
    g_fake_ds.ids = ids_20k;
    g_fake_ds.count = 20000;
    g_fake_ds.cate_name = "ALBUM";
    g_fake_ds.cate_val = "Kind of Blue";
    g_fake_ds.type_flag = 1;
    g_rand_val = 19999u;
    CHECK(cb(&g_fake_btn, 0, 0) == 1, "ret 1");
    CHECK(g_play_id == ids_20k[19999], "last track");
    CHECK(g_play_a && strcmp(g_play_a, "ALBUM") == 0 && g_play_b && strcmp(g_play_b, "Kind of Blue") == 0, "cate args");
    CHECK(g_play_is_artist == 0, "is_artist == 0");
    pass_count++;

    /* 12. count == 20000, Artist (type_flag == 2) + win == NULL */
    name = "T12_click_artist_scope_win_null";
    reset_state();
    g_fake_ds.ids = ids_20k;
    g_fake_ds.count = 20000;
    g_fake_ds.artist_name = "Miles Davis";
    g_fake_ds.artist_val = "All";
    g_fake_ds.type_flag = 2;
    g_ret_win_find = NULL;
    g_rand_val = 20001u;
    CHECK(cb(&g_fake_btn, 0, 0) == 1, "ret 1");
    CHECK(g_block_calls == 0, "no block on NULL win");
    CHECK(g_set_mode_calls == 1 && g_set_mode_arg == 4, "set_play_mode(4)");
    CHECK(g_play_id == ids_20k[1], "20001 % 20000 == 1");
    CHECK(g_play_c && strcmp(g_play_c, "Miles Davis") == 0 && g_play_d && strcmp(g_play_d, "All") == 0, "artist args");
    CHECK(g_play_is_artist == 1, "is_artist == 1");
    pass_count++;

    printf("78-SHUFFLE-BTN-QEMU-ALL-OK (%d/12 scenarios passed)\n", pass_count);
    return 0;
}

int main(void)
{
    return run_tests();
}
