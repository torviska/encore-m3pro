    .set noreorder
    .option pic0

    .section .g_theme_slot, "aw"
    .align 2
    .global g_theme_slot
g_theme_slot:
    .word 0

    /* Raw extracted 78_ blob directly from patched ELF (0x00ac8e50, 432 B) */
    .section .real_78_blob, "ax"
    .global fioui_create_song_list_win_raw
fioui_create_song_list_win_raw:
    .incbin "78_player_58m_70_shuffle_btn.elf", 0x6c8e50, 0x1b0

    /* Raw extracted hook word directly from patched ELF (0x005dc36c, jal 0x00ac8e50; nop) */
    .section .real_hook_site, "ax"
    .global call_via_real_hook
call_via_real_hook:
    addiu   $sp, $sp, -24
    sw      $ra, 20($sp)
    .incbin "78_player_58m_70_shuffle_btn.elf", 0x1dc36c, 0x8
    lw      $ra, 20($sp)
    jr      $ra
    addiu   $sp, $sp, 24

    .macro STUB_TRAMP sec, sym
    .section \sec, "ax"
    la      $t9, \sym
    jr      $t9
    nop
    .endm

    STUB_TRAMP .stub_set_play_mode,         stub_set_play_mode
    STUB_TRAMP .stub_play_through_db,       stub_play_through_db
    STUB_TRAMP .stub_window_block_msg,      stub_window_block_msg
    STUB_TRAMP .stub_find_win_by_id,        stub_find_win_by_id
    STUB_TRAMP .stub_init_theme_toolbar,    stub_init_theme_toolbar
    STUB_TRAMP .stub_get_toolbar_rand_n,    stub_get_toolbar_rand_n
    STUB_TRAMP .stub_get_toolbar_rand_p,    stub_get_toolbar_rand_p
    STUB_TRAMP .stub_container_get_content, stub_container_get_content
    STUB_TRAMP .stub_create_tc_win_ex,      stub_create_tc_win_ex
    STUB_TRAMP .stub_create_image_view,     stub_create_image_view
    STUB_TRAMP .stub_iv_set_press_path,     stub_iv_set_press_path
    STUB_TRAMP .stub_fslv_get_data_set,     stub_fslv_get_data_set
    STUB_TRAMP .stub_sqlite3_randomness,    stub_sqlite3_randomness
