    .set noreorder
    .option pic0

    .section .g_last_cov_sig, "aw"
    .align 2
    .global g_last_cov_sig
g_last_cov_sig:
    .word 0

    .section .g_cached_pal, "aw"
    .align 2
    .global g_cached_pal
g_cached_pal:
    .space 48

    .section .g_last_idle, "aw"
    .align 2
    .global g_last_idle
g_last_idle:
    .word 0

    .section .g_shuffle_label, "aw"
    .align 2
    .global g_shuffle_label
g_shuffle_label:
    .space 16

    .section .g_music_label, "aw"
    .align 2
    .global g_music_label
g_music_label:
    .space 16

    .section .g_marquee_state, "aw"
    .align 2
    .global g_marquee_state
g_marquee_state:
    .space 32

    .section .g_mq_timer, "aw"
    .align 2
    .global g_mq_timer
g_mq_timer:
    .space 20

    /* Raw extracted 93 blob directly from 93_player_encore_alpha3.elf (off 0x830000, 13136 = 0x3350 B) */
    .section .real_85_blob, "ax"
    .global raw_fiolock_draw_bg
raw_fiolock_draw_bg:
    .incbin "98d_player_encore_beta4.elf", 0x830000, 0x6db0

    .global call_tick_with_s8
    .text
call_tick_with_s8:
    addiu   $sp, $sp, -48
    sw      $ra, 44($sp)
    sw      $s8, 40($sp)
    move    $s8, $sp
    sw      $a0, 24($s8)
    sw      $a1, 28($s8)
    jal     0x00b31ff4
    nop
    lw      $s8, 40($sp)
    lw      $ra, 44($sp)
    jr      $ra
    addiu   $sp, $sp, 48

    .global call_create_with_s8
call_create_with_s8:
    addiu   $sp, $sp, -48
    sw      $ra, 44($sp)
    sw      $s8, 40($sp)
    move    $s8, $sp
    sw      $a0, 24($s8)
    sw      $a1, 28($s8)
    jal     0x00b31de8
    nop
    lw      $s8, 40($sp)
    lw      $ra, 44($sp)
    jr      $ra
    addiu   $sp, $sp, 48

    .macro STUB_TRAMP sec, sym
    .section \sec, "ax"
    la      $t9, \sym
    jr      $t9
    nop
    .endm

    STUB_TRAMP .stub_refresh_screen,     stub_refresh_screen
    STUB_TRAMP .stub_caculate_text_size, stub_caculate_text_size
    STUB_TRAMP .stub_get_pedo_status,    stub_get_pedo_status
    STUB_TRAMP .stub_set_play_mode,      stub_set_play_mode
    STUB_TRAMP .stub_play_through_db,    stub_play_through_db
    STUB_TRAMP .stub_get_time_mode,      stub_get_time_mode
    STUB_TRAMP .stub_create_timer_svc,   stub_create_timer_svc
    STUB_TRAMP .stub_cancel_timing,      stub_cancel_timing
    STUB_TRAMP .stub_start_new_job,      stub_start_new_job
    STUB_TRAMP .stub_set_exec_count,     stub_set_exec_count
    STUB_TRAMP .stub_window_block_msg,   stub_window_block_msg
    STUB_TRAMP .stub_find_win_by_id,     stub_find_win_by_id
    STUB_TRAMP .stub_count_songs,        stub_count_songs
    STUB_TRAMP .stub_query_ids,          stub_query_ids
    STUB_TRAMP .stub_get_play_status,    stub_get_play_status
    STUB_TRAMP .stub_ExecSql,            stub_ExecSql
    STUB_TRAMP .stub_get_play_cov_hdc,   stub_get_play_cov_hdc
    STUB_TRAMP .stub_get_cov_type,       stub_get_cov_type
    STUB_TRAMP .stub_set_cov_watcher,    stub_set_cov_watcher
    STUB_TRAMP .stub_rm_cov_watcher,     stub_rm_cov_watcher
    STUB_TRAMP .stub_share_get_size,     stub_share_get_size
    STUB_TRAMP .stub_init_theme_ls,      stub_init_theme_ls
    STUB_TRAMP .stub_show_playing_win,   stub_show_playing_win
    STUB_TRAMP .stub_toolbar_show,       stub_toolbar_show
    STUB_TRAMP .stub_search_vg_by_id,    stub_search_vg_by_id
    STUB_TRAMP .stub_SetRect,            stub_SetRect
    STUB_TRAMP .stub_sqlite_rand,        stub_sqlite_rand
    STUB_TRAMP .stub_sprintf,            stub_sprintf
    STUB_TRAMP .stub_DrawTextEx2,        stub_DrawTextEx2
    STUB_TRAMP .stub_free,               stub_free
    STUB_TRAMP .stub_UnlockDC,           stub_UnlockDC
    STUB_TRAMP .stub_malloc,             stub_malloc
    STUB_TRAMP .stub_SelectClipRect,     stub_SelectClipRect
    STUB_TRAMP .stub_FillBoxWithBmp,     stub_FillBoxWithBmp
    STUB_TRAMP .stub_LockDC,             stub_LockDC
    STUB_TRAMP .stub_FillBmpPartInBox,   stub_FillBmpPartInBox
    STUB_TRAMP .stub_get_play_mode,      stub_get_play_mode
    STUB_TRAMP .stub_get_text,           stub_get_text
    STUB_TRAMP .stub_lg_os_ticks_64bit,  stub_lg_os_ticks_64bit
    STUB_TRAMP .stub_power_key_scr_act,  stub_power_key_scr_act
    STUB_TRAMP .stub_get_cur_window,     stub_get_cur_window
    STUB_TRAMP .stub_st_start_scroll,    stub_st_start_scroll
    STUB_TRAMP .stub_set_st_view_text,   stub_set_st_view_text
    STUB_TRAMP .stub_text_view_set_text, stub_text_view_set_text
    STUB_TRAMP .stub_text_view_scroll,   stub_text_view_scroll
    STUB_TRAMP .stub_disp_update_idx,    stub_disp_update_idx
    STUB_TRAMP .stub_get_random_next,    stub_get_random_next
    STUB_TRAMP .stub_get_random_pre,     stub_get_random_pre
    STUB_TRAMP .stub_draw_list_item_txt, stub_draw_list_item_txt
    STUB_TRAMP .stub_dismiss_win_id,     stub_dismiss_win_id
    STUB_TRAMP .stub_av_delay,           stub_av_delay
    STUB_TRAMP .stub_tv_need_scroll,     stub_tv_need_scroll
    STUB_TRAMP .stub_ps_item_draw_orig,  stub_ps_item_draw_orig
    STUB_TRAMP .stub_ps_item_click_orig, stub_ps_item_click_orig
    STUB_TRAMP .stub_open64,             stub_open64
    STUB_TRAMP .stub_close,              stub_close
    STUB_TRAMP .stub_read,               stub_read
    STUB_TRAMP .stub_write,              stub_write
    STUB_TRAMP .stub_ioctl,              stub_ioctl
    STUB_TRAMP .stub_mkdir,              stub_mkdir
    STUB_TRAMP .stub_access,             stub_access
    STUB_TRAMP .stub_is_file_exit,       stub_is_file_exit
    STUB_TRAMP .stub_about_click_orig,   stub_about_click_orig

    .section .stub_show_vol_win, "ax", @progbits
    j stub_show_vol_win
    nop
    .section .stub_get_playing_song, "ax", @progbits
    j stub_get_playing_song
    nop
    .section .stub_get_code_info, "ax", @progbits
    j stub_get_code_info
    nop
    .section .stub_create_seek_bar, "ax", @progbits
    j stub_create_seek_bar
    nop
    .section .stub_seek_bar_draw, "ax", @progbits
    j stub_seek_bar_draw
    nop
    .section .stub_SetDCAttr, "ax", @progbits
    jr $ra
    nop
    .section .stub_FillBox, "ax", @progbits
    jr $ra
    nop

    .section .stub_time_fn, "ax", @progbits
    j stub_time_fn
    nop

    .section .stub_rand_db_next, "ax", @progbits
    li $v0, -1
    jr $ra
    nop
    .section .stub_rand_db_pre, "ax", @progbits
    li $v0, -1
    jr $ra
    nop
