SECTIONS
{
  .stub_refresh_screen     0x00424760 : { *(.stub_refresh_screen) }
  .stub_caculate_text_size 0x00431c64 : { *(.stub_caculate_text_size) }
  .stub_get_pedo_status    0x00433db0 : { *(.stub_get_pedo_status) }
  .stub_set_play_mode      0x00435dd0 : { *(.stub_set_play_mode) }
  .stub_play_through_db    0x0044f480 : { *(.stub_play_through_db) }
  .stub_get_time_mode      0x004666a0 : { *(.stub_get_time_mode) }
  .stub_create_timer_svc   0x0046b310 : { *(.stub_create_timer_svc) }
  .stub_cancel_timing      0x0046b734 : { *(.stub_cancel_timing) }
  .stub_start_new_job      0x0046c0e4 : { *(.stub_start_new_job) }
  .stub_set_exec_count     0x0046d010 : { *(.stub_set_exec_count) }
  .stub_window_block_msg   0x00470f5c : { *(.stub_window_block_msg) }
  .stub_find_win_by_id     0x0047226c : { *(.stub_find_win_by_id) }
  .stub_count_songs        0x0047fdac : { *(.stub_count_songs) }
  .stub_query_ids          0x0047fee8 : { *(.stub_query_ids) }
  .stub_get_play_status    0x004c2750 : { *(.stub_get_play_status) }
  .stub_ExecSql            0x0047647c : { *(.stub_ExecSql) }
  .stub_get_play_cov_hdc   0x004cf400 : { *(.stub_get_play_cov_hdc) }
  .stub_get_cov_type       0x004d0c1c : { *(.stub_get_cov_type) }
  .stub_set_cov_watcher    0x004d0cf0 : { *(.stub_set_cov_watcher) }
  .stub_rm_cov_watcher     0x004d110c : { *(.stub_rm_cov_watcher) }
  .stub_share_get_size     0x004d2fa8 : { *(.stub_share_get_size) }
  .stub_init_theme_ls      0x004ef004 : { *(.stub_init_theme_ls) }
  .stub_show_playing_win   0x005893b0 : { *(.stub_show_playing_win) }
  .stub_toolbar_show       0x00600e70 : { *(.stub_toolbar_show) }
  .stub_search_vg_by_id    0x00610278 : { *(.stub_search_vg_by_id) }
  .stub_SetRect            0x00666e80 : { *(.stub_SetRect) }
  .stub_sqlite_rand        0x007ae54c : { *(.stub_sqlite_rand) }
  .stub_sprintf            0x00ac6c30 : { *(.stub_sprintf) }
  .stub_DrawTextEx2        0x00ac7030 : { *(.stub_DrawTextEx2) }
  .stub_free               0x00ac7450 : { *(.stub_free) }
  .stub_UnlockDC           0x00ac7950 : { *(.stub_UnlockDC) }
  .stub_malloc             0x00ac7c70 : { *(.stub_malloc) }
  .stub_SelectClipRect     0x00ac7db0 : { *(.stub_SelectClipRect) }
  .stub_FillBoxWithBmp     0x00ac7df0 : { *(.stub_FillBoxWithBmp) }
  .stub_LockDC             0x00ac8030 : { *(.stub_LockDC) }
  .stub_FillBmpPartInBox   0x00ac8260 : { *(.stub_FillBmpPartInBox) }
  .g_last_cov_sig          0x00b29b00 : { *(.g_last_cov_sig) }
  .g_cached_pal            0x00b29b04 : { *(.g_cached_pal) }
  .g_last_idle             0x00b29b38 : { *(.g_last_idle) }
  .g_shuffle_label         0x00b29b40 : { *(.g_shuffle_label) }
  .g_music_label           0x00b29b50 : { *(.g_music_label) }
  .g_marquee_state         0x00b29b60 : { *(.g_marquee_state) }
  .g_mq_timer              0x00b29b80 : { *(.g_mq_timer) }
  .real_85_blob            0x00b30000 : { *(.real_85_blob) }
}
INSERT BEFORE .text;
