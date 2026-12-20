SECTIONS
{
  .stub_set_play_mode         0x00435dd0 : { *(.stub_set_play_mode) }
  .stub_play_through_db       0x0044f480 : { *(.stub_play_through_db) }
  .stub_window_block_msg      0x00470f5c : { *(.stub_window_block_msg) }
  .stub_find_win_by_id        0x0047226c : { *(.stub_find_win_by_id) }
  .stub_init_theme_toolbar    0x004ebe64 : { *(.stub_init_theme_toolbar) }
  .stub_get_toolbar_rand_n    0x0050c294 : { *(.stub_get_toolbar_rand_n) }
  .stub_get_toolbar_rand_p    0x0050c2fc : { *(.stub_get_toolbar_rand_p) }
  .real_hook_site             0x005dc36c : { *(.real_hook_site) }
  .stub_container_get_content 0x0062525c : { *(.stub_container_get_content) }
  .stub_create_tc_win_ex      0x0068c360 : { *(.stub_create_tc_win_ex) }
  .stub_create_image_view     0x0068fa0c : { *(.stub_create_image_view) }
  .stub_iv_set_press_path     0x0068fb24 : { *(.stub_iv_set_press_path) }
  .stub_fslv_get_data_set     0x0069d150 : { *(.stub_fslv_get_data_set) }
  .stub_sqlite3_randomness    0x007ae54c : { *(.stub_sqlite3_randomness) }
  .real_78_blob               0x00ac8e50 : { *(.real_78_blob) }
  .g_theme_slot               0x00af0f14 : { *(.g_theme_slot) }
}
INSERT BEFORE .text;
