SECTIONS
{
  .stub_get_db       0x00475018 : { *(.stub_get_db) }
  .stub_release_db   0x00476130 : { *(.stub_release_db) }
  .stub_safe_release 0x0053a4c0 : { *(.stub_safe_release) }
  .real_load         0x005bdc18 : { *(.real_load) }
  .real_unload       0x005bdc64 : { *(.real_unload) }
  .real_destroy      0x005bddd0 : { *(.real_destroy) }
  .real_getter       0x005be004 : { *(.real_getter) }
  .stub_query_fb     0x005be0c4 : { *(.stub_query_fallback) }
  .real_remove       0x005c02d8 : { *(.real_remove) }
  .stub_col_int      0x007697ac : { *(.stub_col_int) }
  .stub_col_text     0x00792884 : { *(.stub_col_text) }
  .stub_finalize     0x007d2d3c : { *(.stub_finalize) }
  .stub_step         0x007e0244 : { *(.stub_step) }
  .stub_prepare      0x007f6568 : { *(.stub_prepare) }
  .stub_realloc      0x00ac6ed0 : { *(.stub_realloc) }
  .stub_malloc       0x00ac7c70 : { *(.stub_malloc) }
  .real_blob         0x00ac8640 : { *(.real_blob) }
  .real_tramp        0x00ac8e30 : { *(.real_tramp) }
  .dbmgr             0x00af0f10 : { *(.dbmgr) }
}
INSERT BEFORE .text;
