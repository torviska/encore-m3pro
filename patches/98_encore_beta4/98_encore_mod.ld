OUTPUT_FORMAT("elf32-tradlittlemips")
OUTPUT_ARCH(mips)
ENTRY(fiolock_draw_bg)

get_cover_using_type           = 0x004d0c1c;
get_playing_cover_hdc          = 0x004cf400;
share_info_get_size            = 0x004d2fa8;
LockDC                         = 0x00ac8030;
UnlockDC                       = 0x00ac7950;
FillBoxWithBitmap              = 0x00ac7df0;
FillBitmapPartInBox            = 0x00ac8260;
init_theme_lock_screen         = 0x004ef004;
set_watcher_wait_for_cover     = 0x004d0cf0;
remove_watcher_wait_for_cover  = 0x004d110c;
toolbar_show                   = 0x00600e70;
get_pedometer_service_status   = 0x00433db0;
refresh_screen                 = 0x00424760;

get_time_mode                  = 0x004666a0;
get_play_status                = 0x004c2750;
sprintf                        = 0x00ac6c30;
SetRect                        = 0x00666e80;
DrawTextEx2                    = 0x00ac7030;
search_view_group_by_id        = 0x00610278;
caculate_text_size             = 0x00431c64;
SelectClipRect                 = 0x00ac7db0;
create_timer_service           = 0x0046b310;
set_exec_count                 = 0x0046d010;
start_new_job                  = 0x0046c0e4;
cancel_timing                  = 0x0046b734;

count_song_from_song_table     = 0x0047fdac;
query_ids_from_song_table      = 0x0047fee8;
malloc                         = 0x00ac7c70;
free                           = 0x00ac7450;
sqlite3_randomness             = 0x007ae54c;
find_win_by_id                 = 0x0047226c;
window_block_msg               = 0x00470f5c;
set_play_mode                  = 0x00435dd0;
play_through_db                = 0x0044f480;
show_new_playing_win           = 0x005893b0;
ExecSql                        = 0x0047647c;

get_play_mode                  = 0x004356bc;
get_text                       = 0x0051fad0;
lg_os_ticks_64bit              = 0x0053d838;
power_key_screen_action        = 0x004a0540;
get_cur_window                 = 0x00471e10;
st_start_scroll                = 0x006989e8;
set_st_view_text               = 0x00696f48;
text_view_set_text             = 0x006990a0;
text_view_start_scroll         = 0x00698ebc;
disp_update_play_idx           = 0x005930a4;
get_random_next                = 0x00462684;
get_random_pre                 = 0x00462d8c;
draw_list_item_with_text_value = 0x0062a9f4;
dismiss_window_id_wrap         = 0x00470bfc;
av_delay                       = 0x00418d60;
text_view_need_scroll          = 0x00698e84;
play_setting_item_draw_orig    = 0x00558410;
play_setting_item_click_orig   = 0x00557fb0;
open64                         = 0x00ac81c0;
close                          = 0x00ac7b90;
read                           = 0x00ac7350;
write                          = 0x00ac7040;
ioctl                          = 0x00ac75e0;
mkdir                          = 0x00ac6cf0;
access                         = 0x00ac74e0;
is_file_exit                   = 0x0054565c;
about_item_click_orig          = 0x005655dc;
show_volumn_setting_win        = 0x0055bf00;
get_playing_song               = 0x004c5dd0;
get_playing_song_code_info     = 0x004cd224;
create_touch_seek_bar_ex       = 0x0063914c;
seek_bar_on_draw_orig          = 0x006399d4;
SetDCAttr                      = 0x00ac6c00;
FillBox                        = 0x00ac7de0;
time_fn                        = 0x00ac7c00;
get_random_db_next_orig        = 0x00464338;
get_random_db_pre_orig         = 0x00464634;

SECTIONS
{
    . = 0x00b30000;
    .text : {
        KEEP(*(.text.fiolock_draw_bg))
        KEEP(*(.text.fiolock_erase))
        KEEP(*(.text.fiolock_erase_card))
        KEEP(*(.text.fiolock_glass_card))
        KEEP(*(.text.fiolock_create))
        KEEP(*(.text.fiolock_remove))
        KEEP(*(.text.fiolock_tick))
        KEEP(*(.text.fiolock_mq_timer_cb))
        KEEP(*(.text.fiolock_fmt_date))
        KEEP(*(.text.fiolock_set_clock_rect))
        KEEP(*(.text.fiolock_draw_date_text))
        KEEP(*(.text.fiolock_get_battery_view))
        KEEP(*(.text.fiolock_layout_bat))
        KEEP(*(.text.fiolock_bat_layout_tramp))
        KEEP(*(.text.fiolock_draw_title_marquee))
        KEEP(*(.text.fiolock_draw_artist_marquee))
        KEEP(*(.text.fiolock_about_model))
        KEEP(*(.text.fiolock_about_fw))
        KEEP(*(.text.fiohome_shuffle_name))
        KEEP(*(.text.fiohome_shuffle_click))
        KEEP(*(.text.fioartist_sort))
        KEEP(*(.text.fiokey_vol_tramp))
        KEEP(*(.text.fiokey_on_vol_key))
        KEEP(*(.text.fiokey_power_screen_hook))
        KEEP(*(.text.fioscr_defer_vol_popup))
        KEEP(*(.text.fioscr_capture_bmp))
        KEEP(*(.text.fionp_update_title))
        KEEP(*(.text.fionp_update_artist))
        KEEP(*(.text.fionp_update_idx))
        KEEP(*(.text.fionp_create_seek_bar_hook))
        KEEP(*(.text.fionp_seek_bar_draw_hook))
        KEEP(*(.text.fioshuf_get_next_hook))
        KEEP(*(.text.fioshuf_get_pre_hook))
        KEEP(*(.text.fioshuf_db_next_hook))
        KEEP(*(.text.fioshuf_db_pre_hook))
        KEEP(*(.text.fioshuf_post_init_db))
        KEEP(*(.text.fioplay_setting_count))
        KEEP(*(.text.fioplay_setting_draw))
        KEEP(*(.text.fioplay_setting_click))
        KEEP(*(.text.fioset_check_dev_tool))
        KEEP(*(.text.fioabout_item_click))
        KEEP(*(.text.fioscrb_tick))
        *(.text*)
        *(.rodata*)
    }
    /DISCARD/ : {
        *(.comment)
        *(.pdr)
        *(.reginfo)
        *(.MIPS.abiflags)
        *(.gnu.attributes)
        *(.eh_frame)
        *(.bss*)
        *(.data*)
    }
}
