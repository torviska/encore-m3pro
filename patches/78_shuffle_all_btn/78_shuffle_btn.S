/*
 * 78_shuffle_btn.S — Botao nativo "Shuffle All" na barra de titulo da lista de musicas
 * FiiO M3 Pro (FW 1.1.1) — MIPS32r2 / O32, freestanding, zero GOT/.data/.bss/relocs.
 *
 * Hook unico em show_song_win_list_ex (0x005dc36c):
 *   jal 0x00ac8e50  (fioui_create_song_list_win)
 *
 * Alocacao: 0x00ac8e50..0x00ac9000 (432 B exatos, 4 B de guarda zerada apos 58M em 0x00ac8e4c).
 *
 * Nota sobre $a0 em fioui_shuffle_all_onclick:
 *   image_view_on_touch (0x00690a58) carrega btn->on_click via lw v0, 88(a0)
 *   antes de jalr v0, logo $a0 != NULL e invariante de chamada.
 */

    .set noreorder
    .set noat

    .equ ADDR_G_THEME_HI,       0x00af
    .equ ADDR_G_THEME_LO,       0x0f14

    .equ OFF_THEME_TOOLBAR,     0x54
    .equ OFF_VIEW_ON_CLICK,     0x58
    .equ OFF_VIEW_PARENT,       0xb8
    .equ OFF_VIEW_MARGIN_RIGHT, 0xf0
    .equ OFF_WRAPPER_DS,        0x44
    .equ OFF_DS_IDS,            0x00
    .equ OFF_DS_CATE_NAME,      0x08
    .equ OFF_DS_CATE_VAL,       0x0c
    .equ OFF_DS_ARTIST_NAME,    0x10
    .equ OFF_DS_ARTIST_VAL,     0x14
    .equ OFF_DS_TYPE_FLAG,      0x1c
    .equ OFF_DS_COUNT,          0x20

    .equ PLAY_MODE_RANDOM,      4
    .equ SONG_LIST_WIN_ID,      4
    .equ BTN_MARGIN_RIGHT_PX,   14

    .section .text.fioui_entry, "ax", @progbits
    .globl fioui_create_song_list_win
fioui_create_song_list_win:
    addiu   $sp, $sp, -32
    sw      $ra, 28($sp)
    sw      $s1, 24($sp)
    sw      $s0, 20($sp)
    sw      $a0, 32($sp)                /* O32 home slots do caller */
    sw      $a1, 36($sp)
    sw      $a2, 40($sp)

    lui     $t0, ADDR_G_THEME_HI
    lw      $t0, ADDR_G_THEME_LO($t0)   /* theme = *g_theme */
    beqz    $t0, .Ldone_create
    move    $s1, $zero                  /* btn = NULL */
    lw      $s0, OFF_THEME_TOOLBAR($t0) /* toolbar = theme->toolbar */
    bnez    $s0, .Lhave_toolbar
    nop
    jal     init_theme_toolbar
    nop
    lui     $t0, ADDR_G_THEME_HI
    lw      $t0, ADDR_G_THEME_LO($t0)
    lw      $s0, OFF_THEME_TOOLBAR($t0)
    beqz    $s0, .Ldone_create
    nop

.Lhave_toolbar:
    jal     get_toolbar_random_mode_n
    move    $a0, $s0
    beqz    $v0, .Ldone_create
    move    $a0, $v0
    jal     create_image_view
    move    $a1, $zero
    beqz    $v0, .Ldone_create
    move    $s1, $v0                    /* btn = v0 */

    jal     get_toolbar_random_mode_p
    move    $a0, $s0
    beqz    $v0, .Lcfg_btn
    move    $a1, $v0
    jal     image_view_set_press_path
    move    $a0, $s1

.Lcfg_btn:
    li      $t0, BTN_MARGIN_RIGHT_PX
    sw      $t0, OFF_VIEW_MARGIN_RIGHT($s1)
    la      $t0, fioui_shuffle_all_onclick
    sw      $t0, OFF_VIEW_ON_CLICK($s1)

.Ldone_create:
    lw      $a0, 32($sp)
    lw      $a1, 36($sp)
    lw      $a2, 40($sp)
    move    $a3, $s1
    lw      $s0, 20($sp)
    lw      $s1, 24($sp)
    lw      $ra, 28($sp)
    j       create_title_container_win_ex
    addiu   $sp, $sp, 32

    .section .text.fioui_click, "ax", @progbits
    .globl fioui_shuffle_all_onclick
fioui_shuffle_all_onclick:
    addiu   $sp, $sp, -40
    sw      $ra, 36($sp)
    sw      $s1, 32($sp)
    sw      $s0, 28($sp)

    lw      $v0, OFF_VIEW_PARENT($a0)   /* title_rl */
    beqz    $v0, .Lret1
    sw      $zero, 24($sp)              /* r = 0 */
    lw      $a0, OFF_VIEW_PARENT($v0)   /* container_ll */
    beqz    $a0, .Lret1
    nop
    jal     container_get_content
    nop
    beqz    $v0, .Lret1
    move    $a0, $v0
    jal     fslv_get_data_set
    nop
    beqz    $v0, .Lret1
    nop
    lw      $s0, OFF_WRAPPER_DS($v0)    /* ds = wrapper->ds */
    beqz    $s0, .Lret1
    nop

    lw      $s1, OFF_DS_COUNT($s0)      /* count */
    blez    $s1, .Lret1
    lw      $t0, OFF_DS_IDS($s0)        /* ids */
    beqz    $t0, .Lret1
    addiu   $a1, $sp, 24                /* &r */

    jal     sqlite3_randomness
    li      $a0, 4
    lw      $t0, 24($sp)
    divu    $zero, $t0, $s1
    mfhi    $s1                         /* first_idx = r % count */

    jal     find_win_by_id
    li      $a0, SONG_LIST_WIN_ID
    beqz    $v0, .Lplay
    move    $a0, $v0
    jal     window_block_msg
    li      $a1, 1

.Lplay:
    jal     set_play_mode
    li      $a0, PLAY_MODE_RANDOM

    lw      $t0, OFF_DS_IDS($s0)
    sll     $s1, $s1, 2
    addu    $t0, $t0, $s1
    lw      $a0, 0($t0)                 /* ids[first_idx] */
    lw      $a1, OFF_DS_CATE_NAME($s0)
    lw      $a2, OFF_DS_CATE_VAL($s0)
    lw      $a3, OFF_DS_ARTIST_NAME($s0)
    lw      $t1, OFF_DS_ARTIST_VAL($s0)
    lw      $t2, OFF_DS_TYPE_FLAG($s0)
    xori    $t2, $t2, 2
    sltiu   $t2, $t2, 1                 /* (type_flag == 2) */
    sw      $t1, 16($sp)
    jal     play_through_db
    sw      $t2, 20($sp)

.Lret1:
    lw      $s0, 28($sp)
    lw      $s1, 32($sp)
    lw      $ra, 36($sp)
    li      $v0, 1
    jr      $ra
    addiu   $sp, $sp, 40
