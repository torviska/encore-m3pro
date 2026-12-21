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
        *(.text*)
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
