#!/usr/bin/env python3
"""
85_patchar_player_encore_r85.py
Encore M3Pro v1.1.2-alpha.3 (Round 85) — Lock Screen Polish + App Removal.

Includes everything validated on hardware in Rounds 81-84:
  - 58M single-scan SQLite title cache
  - 70 Fisher-Yates in-place O(N) shuffle
  - 78 native Shuffle All button in the song-list titlebar
  - Apple Music-style lock screen (252x252 rounded album art ABOVE controls,
    dynamic 4-corner gradient, partial-erase cache, dirty |= 0x3f, unlock y=685,
    no black placeholder square, no starry horizontal bars)
  - Clean 3x2 Home menu + direct Shuffle All button (id=6, red icon)
  - Linux 3.10.14 set_brk/.bss fix (all 3 PT_LOAD segments filesz == memsz)
  - libminigui __mg_gdilock deadlock fix (zero nested LockDC calls)
  - About screen branding: "Encore M3Pro" / "FW 1.1.2-alpha.3"

New in Round 85:
  1. Center clock, date, and battery vertically on the lock screen when nothing
     is playing (IDLE_SHIFT_Y = +250 px).
  2. Remove "AM"/"PM" on the lock screen in 24h mode (get_time_mode() != 1) so
     date and weekday stay horizontally centered.
  3. Translucent frosted glass playback controls card (fiolock_draw_glass_card)
     replacing the solid matte grey box bitmap at y=498.
  4. Remove Calculator & E-book from the swipe-down quick menu (centering
     Recorder at x=134) and neutralize show_calculator_win, show_ebook_scan_win,
     show_ebook_main_win, and show_pictures_list_win entrypoints globally.
"""

import hashlib
import os
import struct
import subprocess
import sys

BASE = "/home/antigravity/FiiO-M3Pro"
ELF_78 = os.path.join(BASE, "78_player_58m_70_shuffle_btn.elf")
ELF_85_MOD = os.path.join(BASE, "108_encore_mod.elf")
BIN_85 = os.path.join(BASE, "108_encore_mod.bin")
ELF_85 = os.path.join(BASE, "108_player_encore_beta9.elf")
OUT_TXT = os.path.join(BASE, "108_validacao_patch_beta9.txt")

EXPECTED_78_SHA = "eb7f80cadecfde0d6b816dbfee1c368b34b202e11ea2dc2734c04eb2428dc102"
VA_BASE = 0x00400000

ORIG_RW_OFF = 0x006c9000
ORIG_RW_VA = 0x00ad9000
ORIG_RW_FSZ = 0x00017f0c
ORIG_RW_MSZ = 0x00050a10

NEW_RW_OFF = 0x007d9000
NEW_RW_SZ = 0x00051000

NEW_SEG_OFF = 0x00830000
NEW_SEG_VA = 0x00b30000
NEW_SEG_SZ = 0x00010000
NEW_SEG_ALIGN = 0x00010000


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def jal_word(target_va: int) -> int:
    assert (target_va & 0x3) == 0
    return 0x0c000000 | ((target_va >> 2) & 0x03ffffff)


def j_word(target_va: int) -> int:
    assert (target_va & 0x3) == 0
    return 0x08000000 | ((target_va >> 2) & 0x03ffffff)


def b_word(from_va: int, to_va: int) -> int:
    rel = (to_va - (from_va + 4)) >> 2
    assert -0x8000 <= rel <= 0x7fff
    return 0x10000000 | (rel & 0xffff)


def get_sym_addrs(elf_path: str) -> dict[str, int]:
    out = subprocess.check_output(["mipsel-linux-gnu-nm", "-n", elf_path], text=True)
    res = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3:
            res[parts[2]] = int(parts[0], 16)
    return res


def main() -> int:
    orig = open(ELF_78, "rb").read()
    sha78 = sha256_bytes(orig)
    assert sha78 == EXPECTED_78_SHA

    blob = open(BIN_85, "rb").read()
    shabin = sha256_bytes(blob)
    assert 0 < len(blob) <= NEW_SEG_SZ

    syms = get_sym_addrs(ELF_85_MOD)
    va_draw = syms["fiolock_draw_bg"]
    va_erase = syms["fiolock_erase_part"]
    va_erase_card = syms["fiolock_erase_part_card"]
    va_glass = syms["fiolock_draw_glass_card"]
    va_create = syms["fiolock_on_create_hook"]
    va_remove = syms["fiolock_on_remove_hook"]
    va_tick = syms["fiolock_tick_hook"]
    va_fmt_date = syms["fiolock_fmt_date"]
    va_clock_rc = syms["fiolock_set_clock_rect"]
    va_date_txt = syms["fiolock_draw_date_text"]
    va_bat_view = syms["fiolock_get_battery_view"]
    va_bat_tramp = syms["fiolock_bat_layout_tramp"]
    va_mq_title = syms["fiolock_draw_title_marquee"]
    va_mq_artist = syms["fiolock_draw_artist_marquee"]
    va_model = syms["fiolock_about_model"]
    va_fw = syms["fiolock_about_fw"]
    va_shuf_name = syms["fiohome_shuffle_name"]
    va_shuf_click = syms["fiohome_shuffle_all_onclick"]
    va_artist_sort = syms["fioartist_sort_ignore_the"]
    va_vol_tramp = syms["fiokey_vol_tramp"]
    va_pow_scr = syms["fiokey_power_screen_hook"]
    va_np_title = syms["fionp_update_title"]
    va_np_artist = syms["fionp_update_artist"]
    va_np_idx = syms["fionp_update_idx"]
    va_shuf_next = syms["fioshuf_get_next_hook"]
    va_shuf_pre = syms["fioshuf_get_pre_hook"]
    va_shuf_db_next = syms["fioshuf_db_next_hook"]
    va_shuf_db_pre = syms["fioshuf_db_pre_hook"]
    va_shuf_post = syms["fioshuf_post_init_db"]
    va_ps_count = syms["fioplay_setting_count"]
    va_ps_draw = syms["fioplay_setting_draw"]
    va_ps_click = syms["fioplay_setting_click"]
    va_dev_chk = syms["fioset_check_dev_tool"]
    va_defer_vol = syms["fioscr_defer_vol_popup"]
    va_np_sb_ctor = syms["fionp_create_seek_bar_hook"]
    va_np_info_txt = syms["fionp_set_audio_info_text"]
    va_rec_click = syms["fiorecent_albums_onclick"]
    va_rec_name = syms["fiorecent_exec_name_sql"]
    va_rec_code = syms["fiorecent_exec_code_sql"]
    va_rec_dest = syms["fiorecent_album_destroy_hook"]
    va_rec_title = syms["fiorecent_album_title_hook"]
    va_inc_start = syms["fioinc_pthread_create_scan_hook"]
    va_inc_del = syms["fioinc_maybe_delete_all_song"]
    va_inc_ctb = syms["fioinc_maybe_create_song_tb"]
    va_inc_addq = syms["fioinc_add_to_fileq_hook"]
    va_inc_cue = syms["fioinc_parser_cue_hook"]
    va_inc_cnt = syms["fioinc_finish_and_count"]
    va_bat_txt = syms["fiobat_set_text_hook"]
    va_vol_safe = syms["fiovol_safe_boot_vol"]
    va_about_clk = syms["fioabout_item_click"]
    assert va_draw == NEW_SEG_VA

    e_phoff, = struct.unpack_from("<I", orig, 28)
    e_phentsize, e_phnum = struct.unpack_from("<HH", orig, 42)
    assert e_phentsize == 32 and e_phnum == 9

    p4_off = e_phoff + 4 * 32
    assert struct.unpack_from("<8I", orig, p4_off) == (
        1, ORIG_RW_OFF, ORIG_RW_VA, ORIG_RW_VA, ORIG_RW_FSZ, ORIG_RW_MSZ, 6, 0x10000
    )
    p8_off = e_phoff + 8 * 32
    assert struct.unpack_from("<I", orig, p8_off)[0] == 0

    data = bytearray(orig)
    data.extend(b"\x00" * (NEW_SEG_OFF + NEW_SEG_SZ - len(data)))

    data[NEW_RW_OFF:NEW_RW_OFF + ORIG_RW_FSZ] = orig[ORIG_RW_OFF:ORIG_RW_OFF + ORIG_RW_FSZ]
    struct.pack_into("<8I", data, p4_off, 1, NEW_RW_OFF, ORIG_RW_VA, ORIG_RW_VA, NEW_RW_SZ, NEW_RW_SZ, 6, 0x10000)
    struct.pack_into("<8I", data, p8_off, 1, NEW_SEG_OFF, NEW_SEG_VA, NEW_SEG_VA, NEW_SEG_SZ, NEW_SEG_SZ, 5, NEW_SEG_ALIGN)
    data[NEW_SEG_OFF:NEW_SEG_OFF + len(blob)] = blob

    MOVE_A0_V0 = 0x00402021
    MOVE_V0_ZERO = 0x00001021
    JR_RA = 0x03e00008
    NOP = 0x00000000
    ABOUT_RET_VA = 0x00564ad8
    HOME_GRID_DONE_VA = 0x005ac1f8
    HOME_CLICK_RET_VA = 0x005adc54
    QUICK_DESTROY_TOOLBAR_VA = 0x00608c10

    hooks = [
        # Lock screen dynamic background & partial erase (Rounds 81-84)
        (0x006697d4, 0x0c2b1f7c, jal_word(va_draw),   "draw_dial0 wallpaper -> fiolock_draw_bg"),
        (0x00669c80, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 clock erase #1 -> fiolock_erase_part"),
        (0x00669d64, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 clock erase #2 -> fiolock_erase_part"),
        (0x0066a0d0, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 date erase #1 -> fiolock_erase_part"),
        (0x0066a1b4, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 date erase #2 -> fiolock_erase_part"),
        (0x0066a6ac, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 card erase #1 -> fiolock_erase_part"),
        (0x0066a71c, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 card erase #2 -> fiolock_erase_part"),
        (0x0066b08c, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 battery erase #1 -> fiolock_erase_part"),
        (0x0066b170, 0x0c2b2098, jal_word(va_erase),  "draw_dial0 battery erase #2 -> fiolock_erase_part"),
        # Round 92: Route stock starry card bg blits through fiolock_erase_part_card
        (0x0066a8f8, 0x0c2b2098, jal_word(va_erase_card), "draw_dial0 card starry #1 -> fiolock_erase_part_card"),
        (0x0066a9cc, 0x0c2b2098, jal_word(va_erase_card), "draw_dial0 card starry #2 -> fiolock_erase_part_card"),
        # Round 85: Translucent frosted glass playback controls card
        (0x00669a74, 0x0c2b1f7c, jal_word(va_glass),  "draw_dial0 card bg #1 -> fiolock_draw_glass_card"),
        (0x0066aa10, 0x0c2b1f7c, jal_word(va_glass),  "draw_dial0 card bg #2 -> fiolock_draw_glass_card"),
        # Round 85: 24h clock removes AM/PM (both Chinese & non-Chinese branches)
        (0x0066a290, 0x0c2b1b0c, jal_word(va_fmt_date), "draw_dial0 date sprintf (zh) -> fiolock_fmt_date"),
        (0x0066a344, 0x0c2b1b0c, jal_word(va_fmt_date), "draw_dial0 date sprintf (en/other) -> fiolock_fmt_date"),
        # Round 85: Center clock/date/battery vertically when idle
        (0x00669f0c, 0x0c199ba0, jal_word(va_clock_rc), "draw_dial0 clock SetRect -> fiolock_set_clock_rect"),
        (0x0066a464, 0x0c2b1c0c, jal_word(va_date_txt), "draw_dial0 date DrawTextEx2 -> fiolock_draw_date_text"),
        (0x0066af08, 0x0c18409e, jal_word(va_bat_view), "draw_dial0 battery lookup -> fiolock_get_battery_view"),
        # Round 85b: Dynamic battery layout in content_on_layout (leaf-safe trampoline)
        (0x00667bb4, 0x8fc20008, j_word(va_bat_tramp),  "content_on_layout id=1 -> fiolock_bat_layout_tramp"),
        (0x00667bb8, 0x24030064, NOP,                   "content_on_layout id=1 delay slot nop"),
        # Round 87/88: Horizontal marquee scroll on lock screen (120ms timer_service)
        (0x0066accc, 0x0c2b1c0c, jal_word(va_mq_title),  "draw_dial0 title DrawTextEx2 -> fiolock_draw_title_marquee"),
        (0x0066aecc, 0x0c2b1c0c, jal_word(va_mq_artist), "draw_dial0 artist DrawTextEx2 -> fiolock_draw_artist_marquee"),
        # Lock screen lifecycle & touch unlock threshold
        (0x006690f0, 0x34430014, 0x3443003f,          "ls_msg_handler 0x14 -> 0x3f"),
        (0x00669150, 0x34430014, 0x3443003f,          "ls_msg_handler 0x14 -> 0x3f"),
        (0x00668998, 0x0c13bc01, jal_word(va_create), "lock_screen_on_create -> fiolock_on_create_hook"),
        (0x00667dbc, 0x0c18039c, jal_word(va_remove), "on_remove -> fiolock_on_remove_hook"),
        (0x006692d8, 0x0c10cf6c, jal_word(va_tick),   "ls_msg_handler tick -> fiolock_tick_hook"),
        (0x0068ad4c, 0x240301f4, 0x240302ad,          "root_view_on_touch_event unlock y: 500 -> 685"),
        # Lock screen base layout shifts (art above, controls below)
        (0x00669ef8, 0x24a50087, 0x24a5002a,          "clock y: 135 -> 42"),
        (0x00669f04, 0x24060087, 0x2406002a,          "clock y: 135 -> 42"),
        (0x0066a41c, 0x240300db, 0x2403007e,          "date y: 219 -> 126"),
        (0x0066a428, 0x244300db, 0x2443007e,          "date y: 219 -> 126"),
        (0x00667bc4, 0x24030104, 0x240300a2,          "battery id=1 y: 260 -> 162"),
        (0x00667be0, 0x24430104, 0x244300a2,          "battery id=1 y: 260 -> 162"),
        (0x00669a6c, 0x2406012e, 0x240601f2,          "card bg y: 302 -> 498 #1"),
        (0x0066a8f0, 0x2406012e, 0x240601f2,          "card bg y: 302 -> 498 #2"),
        (0x0066a9c4, 0x2406012e, 0x240601f2,          "card bg y: 302 -> 498 #3"),
        (0x0066aa08, 0x2406012e, 0x240601f2,          "card bg y: 302 -> 498 #4"),
        (0x00667b70, 0x2403013d, 0x24030201,          "card id=10 y: 317 -> 513"),
        (0x00667b8c, 0x2443013d, 0x24430201,          "card id=10 y: 317 -> 513"),
        (0x00667e3c, 0x2403013d, 0x24030201,          "lock_set_sideBack_y: 317 -> 513"),
        (0x0066ac24, 0x2403013b, 0x240301ff,          "song title y: 315 -> 511"),
        (0x0066ac4c, 0x2443013b, 0x244301ff,          "song title y: 315 -> 511"),
        (0x0066ae24, 0x2403015e, 0x24030222,          "artist y: 350 -> 546"),
        (0x0066ae4c, 0x2443015e, 0x24430222,          "artist y: 350 -> 546"),
        # About screen branding (get_title idx=0/1)
        (0x005648b8, 0x3c0300a1, jal_word(va_model),  "About idx=0 -> Encore M3Pro"),
        (0x005648bc, 0x8c644450, MOVE_A0_V0,          "About idx=0 delay slot move a0,v0"),
        (0x005648c0, 0xa8440003, b_word(0x005648c0, ABOUT_RET_VA), "About idx=0 -> ret"),
        (0x005648c4, 0xb8440000, NOP,                 "About idx=0 nop"),
        (0x005648f4, 0x3c0300a1, jal_word(va_fw),     "About idx=1 -> FW 1.1.2-alpha.4"),
        (0x005648f8, 0x8c644458, MOVE_A0_V0,          "About idx=1 delay slot move a0,v0"),
        (0x005648fc, 0x24634458, b_word(0x005648fc, ABOUT_RET_VA), "About idx=1 -> ret"),
        (0x00564900, 0x8c630004, NOP,                 "About idx=1 nop"),
        # Round 84/103: Clean Home Menu (Shuffle All id=6, Recent Albums id=7; skip only Picture id=8)
        (0x005ac1ac, 0x0c16b4e8, b_word(0x005ac1ac, HOME_GRID_DONE_VA), "show_action skip id=8 (Picture), keep id=7 (Recent Albums)"),
        (0x005ae004, 0x0c147eb4, jal_word(va_shuf_name),  "main_item_get_name id=6 -> Shuffle All"),
        (0x005adbc4, 0x3c0200a1, jal_word(va_shuf_click), "main_item_click id=6 -> fiohome_shuffle_all_onclick"),
        (0x005adbc8, 0x24447d64, NOP,                     "main_item_click id=6 delay slot nop"),
        (0x005adbcc, 0x0c11d8bf, b_word(0x005adbcc, HOME_CLICK_RET_VA), "main_item_click id=6 -> return 1"),
        (0x005adbd0, 0x00000000, NOP,                     "main_item_click id=6 return delay slot nop"),
        # Round 95 (alpha.4): Ignore leading "The " when sorting Artists (iPod behavior)
        (0x005b5d18, 0x0c11d91f, jal_word(va_artist_sort), "artist_load_data ExecSql(codes) -> fioartist_sort_ignore_the"),
        # Round 85: Swipe-down quick menu — keep only Recorder (centered at x=134)
        (0x00608b28, 0x3c0200af, b_word(0x00608b28, QUICK_DESTROY_TOOLBAR_VA), "create_toolbar_quick_view skip Calc & E-book"),
        (0x00608b2c, 0x8c420f14, NOP,                     "create_toolbar_quick_view delay slot nop"),
        (0x006090b8, 0x24030011, 0x24030086,              "qu_on_layout Recorder x: 17 -> 134 (centered)"),
        (0x006090d0, 0x24430011, 0x24430086,              "qu_on_layout Recorder right += 134"),
        (0x00609594, 0x0c1b5c44, NOP,                     "quick_click disable show_calculator_win"),
        (0x006096a8, 0x0c1bf438, NOP,                     "quick_click disable show_ebook_scan_win"),
        (0x006096c8, 0x0c1bf63c, NOP,                     "quick_click disable show_ebook_main_win"),
        # Round 85: Disable Calculator, E-book & Photo Gallery entrypoints globally
        (0x006d7110, 0x27bdffc8, JR_RA,                   "show_calculator_win -> return 0"),
        (0x006d7114, 0xafbf0034, MOVE_V0_ZERO,            "show_calculator_win delay slot"),
        (0x006fd0e0, 0x27bdffc8, JR_RA,                   "show_ebook_scan_win -> return 0"),
        (0x006fd0e4, 0xafbf0034, MOVE_V0_ZERO,            "show_ebook_scan_win delay slot"),
        (0x006fd8f0, 0x27bdff68, JR_RA,                   "show_ebook_main_win -> return 0"),
        (0x006fd8f4, 0xafbf0094, MOVE_V0_ZERO,            "show_ebook_main_win delay slot"),
        (0x006cd330, 0x27bdff78, JR_RA,                   "show_pictures_list_win -> return 0"),
        (0x006cd334, 0xafbf0084, MOVE_V0_ZERO,            "show_pictures_list_win delay slot"),
        # Round 96 (v1.2.1-beta.1): Hardware Screenshot (Vol+ + Power)
        (0x004aac6c, 0x0c11c784, jal_word(va_vol_tramp), "volumn_key_handler -> fiokey_vol_tramp"),
        (0x004a051c, 0x0c128150, jal_word(va_pow_scr),   "power_key_handle -> fiokey_power_screen_hook"),
        # Round 96 (v1.2.1-beta.1): Now Playing horizontal marquee scrolling
        (0x005a0fa0, 0x0c164bfc, jal_word(va_np_title),  "update_playing_song_info -> fionp_update_title"),
        (0x005a0fb0, 0x0c164c14, jal_word(va_np_artist), "update_playing_song_info -> fionp_update_artist"),
        # Round 96 (v1.2.1-beta.1): Shuffle All session counter + Smart Shuffle
        (0x005a0ffc, 0x0c164c29, jal_word(va_np_idx),    "update_playing_song_info -> fionp_update_idx"),
        (0x0043fab8, 0x0c1189a1, jal_word(va_shuf_next), "get_random_next #1 -> fioshuf_get_next_hook"),
        (0x00442460, 0x0c1189a1, jal_word(va_shuf_next), "get_random_next #2 -> fioshuf_get_next_hook"),
        (0x00448398, 0x0c118b63, jal_word(va_shuf_pre),  "get_random_pre -> fioshuf_get_pre_hook"),
        (0x00441538, 0x0c1190ce, jal_word(va_shuf_db_next), "get_random_db_next #1 -> fioshuf_db_next_hook"),
        (0x00445660, 0x0c1190ce, jal_word(va_shuf_db_next), "get_random_db_next #2 -> fioshuf_db_next_hook"),
        (0x00448ae4, 0x0c11918d, jal_word(va_shuf_db_pre),  "get_random_db_pre -> fioshuf_db_pre_hook"),
        (0x00462380, 0x0c2b1d14, jal_word(va_shuf_post), "init_random_list_db free -> fioshuf_post_init_db"),
        # Round 96 (v1.2.1-beta.1): Play Settings -> Smooth Shuffle toggle (item 9)
        (0x00557c38, 0x3c030055, 0x3c030000 | ((va_ps_count >> 16) & 0xffff), "show_play_settings count lui"),
        (0x00557c3c, 0x24637d80, 0x34630000 | (va_ps_count & 0xffff),          "show_play_settings count ori"),
        (0x00557dc0, 0x3c020056, 0x3c020000 | ((va_ps_draw >> 16) & 0xffff),  "get_play_setting_item_view draw lui"),
        (0x00557dc4, 0x24448410, 0x34440000 | (va_ps_draw & 0xffff),           "get_play_setting_item_view draw ori"),
        (0x00557dc8, 0x3c020055, 0x3c020000 | ((va_ps_click >> 16) & 0xffff), "get_play_setting_item_view click lui"),
        (0x00557dcc, 0x24457fb0, 0x34450000 | (va_ps_click & 0xffff),          "get_play_setting_item_view click ori"),
        # Round 96e: Fix get_text NULL dereference when a key is missing in cached language map
        (0x0051fe88, 0xae02000c, 0x10400002, "get_text cached missing key -> beqz v0, +2 (skip *v0)"),
        (0x0051fe8c, 0x8e02000c, 0xae02000c, "get_text delay slot sw v0, 12(s0)"),
        # Round 96e: Center Now Playing shuffle counter (1/2770) by shifting split x=170 -> x=154 in title_view_on_layout
        (0x00593720, 0x00021043, 0x2402009a, "title_view_on_layout id=3 left split 170 -> 154"),
        (0x00593754, 0x00021043, 0x2402009a, "title_view_on_layout id=3 right split 170 -> 154"),
        (0x005937e8, 0x00021043, 0x2402009a, "title_view_on_layout id=4 left split 170 -> 154"),
        (0x00593814, 0x00021043, 0x2402009a, "title_view_on_layout id=4 right split 170 -> 154"),
        # Round 98c: Fix stock id=4 double-bottom bug (was top+h+old_bottom -> overlapped cover)
        (0x005937c0, 0x00621821, 0x00401825, "title_view_on_layout id=4 bottom: move v1, v0"),
        # Round 99 (v1.4.0-beta.1): Now Playing lossy bitrate (kbps) for MP3/OGG/AAC
        (0x0058b5b8, 0x0c1a6428, jal_word(va_np_info_txt), "update_play_code_info -> fionp_set_audio_info_text"),
        # Round 103 (v1.4.0-beta.5): Clean Home Grid "Recent Albums" (Last 10 Added)
        (0x005adc10, 0x0c1b5c44, jal_word(va_rec_click), "main_item_click id=7 -> fiorecent_albums_onclick"),
        (0x005b38c8, 0x0c11d91f, jal_word(va_rec_name),  "albume_load_data count ExecSql -> fiorecent_exec_name_sql"),
        (0x005b3ac4, 0x0c11d91f, jal_word(va_rec_name),  "albume_load_data name ExecSql -> fiorecent_exec_name_sql"),
        (0x005b3adc, 0x0c11d91f, jal_word(va_rec_code),  "albume_load_data code ExecSql -> fiorecent_exec_code_sql"),
        (0x005b3edc, 0x0c14eebc, jal_word(va_rec_dest),  "album_data_set_destroy unload_bmp -> fiorecent_album_destroy_hook"),
        (0x005b49a4, 0x0c147eb4, jal_word(va_rec_title), "show_album_win_ex get_text -> fiorecent_album_title_hook"),
        # Round 106 (v1.4.0-beta.7): Hardened Incremental / Delta Media Library Scan
        (0x004e1c5c, 0x0c2b2178, jal_word(va_inc_start), "Creator pthread_create(scanFile) -> fioinc_pthread_create_scan_hook"),
        (0x004e62bc, 0x0c1263cd, jal_word(va_inc_del),   "parserFile delete_all_song -> fioinc_maybe_delete_all_song"),
        (0x004e62c4, 0x0c1252ac, jal_word(va_inc_ctb),   "parserFile CreateSongTb -> fioinc_maybe_create_song_tb"),
        (0x004e36d0, 0x0c138aaf, jal_word(va_inc_addq),  "scanFile addToFileQ #1 -> fioinc_add_to_fileq_hook"),
        (0x004e3b78, 0x0c138aaf, jal_word(va_inc_addq),  "scanFile addToFileQ #2 -> fioinc_add_to_fileq_hook"),
        (0x004e1d24, 0x0c1391e6, jal_word(va_inc_cue),   "Creator parser_cue_file -> fioinc_parser_cue_hook"),
        (0x004e1de8, 0x0c125fe5, jal_word(va_inc_cnt),   "Creator Count -> fioinc_finish_and_count"),
        # Round 107 (v1.4.0-beta.8): 1%-step AXP192 battery percentage readout
        (0x0066757c, 0x0c19bd66, jal_word(va_bat_txt),   "lockscreen init get_current_battery_text -> fiobat_set_text_hook"),
        (0x0066f85c, 0x0c19bd66, jal_word(va_bat_txt),   "toolbar_update_charging_battery get_current_battery_text -> fiobat_set_text_hook"),
        # Round 108 (v1.4.0-beta.9): Safe boot/config-reload volume cap (max 20); MAX_VOL stays stock 60
        (0x004244d0, 0x0c151bfa, jal_word(va_vol_safe),  "init_hardware last vol -> fiovol_safe_boot_vol"),
        (0x00424504, 0x0c151bfa, jal_word(va_vol_safe),  "init_hardware custom vol -> fiovol_safe_boot_vol"),
        (0x00434ab4, 0x0c151bfa, jal_word(va_vol_safe),  "load_config_cb last vol -> fiovol_safe_boot_vol"),
        (0x00434ad0, 0x0c151bfa, jal_word(va_vol_safe),  "load_config_cb custom vol -> fiovol_safe_boot_vol"),
        # Round 96f: Android-style 7-tap Developer Tools toggle (About FW -> Settings Tool)
        (0x0056c1f0, 0x0c151597, jal_word(va_dev_chk), "get_setting_count -> fioset_check_dev_tool"),
        # Round 97 (v1.2.2-beta.1): Defer Vol+ popup until release (fix screenshot flash) + NP dynamic seek bar
        (0x004aae10, 0x0c156fc0, jal_word(va_defer_vol),  "volumn_key_handler Vol+ -> fioscr_defer_vol_popup"),
        (0x00597848, 0x0c18e453, jal_word(va_np_sb_ctor), "control_view add_child -> fionp_create_seek_bar_hook"),
        (0x00596448, 0x0c18e453, jal_word(va_np_sb_ctor), "control_2sec_view add_child -> fionp_create_seek_bar_hook"),
        (0x004aaf2c, 0x0c156fc0, jal_word(va_defer_vol),  "volumn_key_handler Vol- -> fioscr_defer_vol_popup"),
        (0x0056c5f4, 0x0c151597, jal_word(va_dev_chk), "setting on_item_click idx=3 -> fioset_check_dev_tool"),
        (0x0056c824, 0x0c151597, jal_word(va_dev_chk), "setting item_view_draw idx=3 -> fioset_check_dev_tool"),
        (0x0056464c, 0x3c020056, 0x3c020000 | ((va_about_clk >> 16) & 0xffff), "get_device_info_item_view click lui"),
        (0x00564650, 0x244555dc, 0x34450000 | (va_about_clk & 0xffff),          "get_device_info_item_view click ori"),
    ]

    authorized = set(range(p4_off, p4_off + 32)) | set(range(p8_off, p8_off + 32))
    for va, exp_w, new_w, desc in hooks:
        off = va - VA_BASE
        cur_w, = struct.unpack_from("<I", orig, off)
        assert cur_w == exp_w, f"{desc}: at 0x{va:08x} found 0x{cur_w:08x}, expected 0x{exp_w:08x}"
        struct.pack_into("<I", data, off, new_w)
        authorized.update(range(off, off + 4))

    diffs_orig = [i for i in range(len(orig)) if orig[i] != data[i]]
    unauth = [i for i in diffs_orig if i not in authorized]
    assert not unauth, f"ERROR: {len(unauth)} unauthorized bytes modified!"

    mapped = []
    elf_bss = elf_brk = 0
    for i in range(e_phnum):
        t, fo, va, pa, fsz, msz, flg, aln = struct.unpack_from("<8I", data, e_phoff + i * 32)
        if t == 1:
            assert (fo % aln) == (va % aln) and fsz == msz
            mapped.append((va, va + fsz, flg))
            elf_bss = max(elf_bss, va + fsz)
            elf_brk = max(elf_brk, va + msz)
    assert elf_bss == elf_brk == 0x00b40000 and (elf_bss & 0xfff) == 0
    assert [s for s, _, _ in mapped] == sorted(s for s, _, _ in mapped)
    assert data[NEW_RW_OFF:NEW_RW_OFF + ORIG_RW_FSZ] == orig[ORIG_RW_OFF:ORIG_RW_OFF + ORIG_RW_FSZ]
    assert all(b == 0 for b in data[NEW_RW_OFF + ORIG_RW_FSZ:NEW_RW_OFF + NEW_RW_SZ])

    with open(ELF_85, "wb") as f:
        f.write(data)
    os.chmod(ELF_85, 0o644)

    dyn_78 = subprocess.check_output(["mipsel-linux-gnu-readelf", "-d", ELF_78], text=True)
    dyn_85 = subprocess.check_output(["mipsel-linux-gnu-readelf", "-d", ELF_85], text=True)
    assert dyn_78 == dyn_85

    sha85 = sha256_bytes(bytes(data))
    report = f"""# ROUND 85 — ENCORE M3PRO v1.1.2-alpha.3 (LOCK SCREEN POLISH + APP REMOVAL)
78_base    SHA-256 : {sha78} ({len(orig)} bytes)
85_blob    SHA-256 : {shabin} ({len(blob)} / {NEW_SEG_SZ} bytes, free={NEW_SEG_SZ - len(blob)} bytes)
85_patched SHA-256 : {sha85} ({len(data)} bytes)

Module symbols (VA 0x{NEW_SEG_VA:08x}):
  fiolock_draw_bg             @ 0x{va_draw:08x}
  fiolock_erase_part          @ 0x{va_erase:08x}
  fiolock_draw_glass_card     @ 0x{va_glass:08x}
  fiolock_on_create_hook      @ 0x{va_create:08x}
  fiolock_on_remove_hook      @ 0x{va_remove:08x}
  fiolock_tick_hook           @ 0x{va_tick:08x}
  fiolock_fmt_date            @ 0x{va_fmt_date:08x}
  fiolock_set_clock_rect      @ 0x{va_clock_rc:08x}
  fiolock_draw_date_text      @ 0x{va_date_txt:08x}
  fiolock_get_battery_view    @ 0x{va_bat_view:08x}
  fiolock_about_model         @ 0x{va_model:08x}  ("Encore M3Pro")
  fiolock_about_fw            @ 0x{va_fw:08x}  ("FW 1.1.2-alpha.3")
  fiohome_shuffle_name        @ 0x{va_shuf_name:08x}  ("Shuffle All")
  fiohome_shuffle_all_onclick @ 0x{va_shuf_click:08x}

Round 85 changes:
  1. Idle lock screen centering: clock/date/battery shift +{250} px when idle.
  2. 24h mode AM/PM removal: trailing " %s" omitted when get_time_mode() != 1.
  3. Glass controls card: translucent 70/30 dark frosted card + 1 px rim light.
  4. Swipe-down quick menu: Calculator & E-book removed; Recorder centered (x=134).
  5. App entrypoints disabled globally: Calculator, E-book, Photo Gallery return 0.

Audit:
  Modified bytes inside 78_ span  : {len(diffs_orig)} (0 unauthorized)
  DYNAMIC section                 : IDENTICAL to 78_
  PT_LOAD filesz==memsz & aligned : OK (elf_bss=elf_brk=0x00b40000)

STATUS: 85-ALPHA3-AUDIT-OK
"""
    with open(OUT_TXT, "w") as f:
        f.write(report)
    print(report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
