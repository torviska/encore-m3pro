OUTPUT_FORMAT("elf32-tradlittlemips")
OUTPUT_ARCH(mips)
ENTRY(fioui_create_song_list_win)

/* Simbolos reais de 57_player_original_para_patch.elf (identicos em 72_) */
init_theme_toolbar          = 0x004ebe64;
get_toolbar_random_mode_n   = 0x0050c294;
get_toolbar_random_mode_p   = 0x0050c2fc;
create_image_view           = 0x0068fa0c;
image_view_set_press_path   = 0x0068fb24;
create_title_container_win_ex = 0x0068c360;
container_get_content       = 0x0062525c;
fslv_get_data_set           = 0x0069d150;
find_win_by_id              = 0x0047226c;
window_block_msg            = 0x00470f5c;
set_play_mode               = 0x00435dd0;
play_through_db             = 0x0044f480;
sqlite3_randomness          = 0x007ae54c;

SECTIONS
{
    . = 0x00ac8e50;
    .text : {
        *(.text.fioui_entry)
        *(.text.fioui_click)
        *(.text*)
    }
    /DISCARD/ : {
        *(.comment)
        *(.pdr)
        *(.reginfo)
        *(.MIPS.abiflags)
        *(.gnu.attributes)
        *(.eh_frame)
    }
}
