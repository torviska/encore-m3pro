    .set noreorder
    .option pic0

/* ---- Hardcoded global DB manager slot at 0x00af0f10 ---- */
    .section .dbmgr, "aw"
    .align 2
    .global g_db_manager_slot
g_db_manager_slot:
    .word 0

/* ---- Raw extracted 58M helper blob at 0x00ac8640 ---- */
    .section .real_blob, "ax"
    .incbin "66_player_58m_experimental.elf", 0x6c8640, 0x7f0

/* ---- Raw extracted epilogue trampoline at 0x00ac8e30 ---- */
    .section .real_tramp, "ax"
    .incbin "66_player_58m_experimental.elf", 0x6c8e30, 0x1c

/* ---- Raw extracted db_load_data hook (0x005bdc38) + frame setup matching original ---- */
    .section .real_load, "ax"
    .global raw_db_load_data
raw_db_load_data:
    addiu   $sp, $sp, -56
    sw      $ra, 52($sp)
    sw      $fp, 48($sp)
    sw      $s0, 44($sp)
    move    $fp, $sp
    lw      $t0, 68($a0)        /* dataset = wrapper+0x44 */
    sw      $t0, 32($fp)
    li      $s0, 0x1337         /* sentinel checked? just preserve */
    .incbin "66_player_58m_experimental.elf", 0x1bdc38, 0x10

/* ---- Raw extracted db_unload_data hook (0x005bdc84) + prologue + continuation ---- */
    .section .real_unload, "ax"
    .global raw_db_unload_data
raw_db_unload_data:
    addiu   $sp, $sp, -40
    sw      $ra, 36($sp)
    sw      $fp, 32($sp)
    move    $fp, $sp
    sw      $a0, 40($fp)
    lw      $v0, 68($a0)        /* dataset = wrapper+0x44 */
    sw      $v0, 28($fp)
    move    $a0, $v0
    .incbin "66_player_58m_experimental.elf", 0x1bdc84, 0x8
    /* Return cleanly after hook (original unload continues into safe_release of rows) */
    move    $v0, $zero
    move    $sp, $fp
    lw      $ra, 36($sp)
    lw      $fp, 32($sp)
    addiu   $sp, $sp, 40
    jr      $ra
    nop

/* ---- Raw extracted db_data_set_destroy hook (0x005bddf0) + real continuation ---- */
    .section .real_destroy, "ax"
    .global raw_db_data_set_destroy
raw_db_data_set_destroy:
    addiu   $sp, $sp, -40
    sw      $ra, 36($sp)
    sw      $fp, 32($sp)
    move    $fp, $sp
    sw      $a0, 40($fp)
    lw      $v0, 68($a0)
    sw      $v0, 24($fp)
    addiu   $a0, $fp, 24
    .incbin "66_player_58m_experimental.elf", 0x1bddf0, 0x34

/* ---- Raw extracted db_song_item_get_title (0x005be004..0x005be06c) verbatim! ---- */
    .section .real_getter, "ax"
    .global raw_db_song_item_get_title
raw_db_song_item_get_title:
    .incbin "66_player_58m_experimental.elf", 0x1be004, 0x6c

/* ---- Raw extracted db_song_data_set_remove tail hook (0x005c02e0..0x005c02fc) ---- */
    .section .real_remove, "ax"
    .global raw_db_song_data_set_remove_tail
raw_db_song_data_set_remove_tail:
    addiu   $sp, $sp, -112
    sw      $ra, 108($sp)
    sw      $fp, 104($sp)
    move    $fp, $sp
    sw      $a0, 116($fp)       /* stmt */
    sw      $a1, 96($fp)        /* dataset */
    lw      $a0, 116($fp)
    .incbin "66_player_58m_experimental.elf", 0x1c02f4, 0x8
    move    $sp, $fp
    lw      $ra, 108($sp)
    lw      $fp, 104($sp)
    addiu   $sp, $sp, 112
    jr      $ra
    nop

/* ---- Exact-address forwarder stubs matching original ELF symbol VAs ---- */
    .section .stub_malloc, "ax"
    j       mock_malloc
    nop

    .section .stub_realloc, "ax"
    j       mock_realloc
    nop

    .section .stub_get_db, "ax"
    j       mock_get_db
    nop

    .section .stub_release_db, "ax"
    j       mock_release_db
    nop

    .section .stub_safe_release, "ax"
    j       mock_safe_release
    nop

    .section .stub_query_fallback, "ax"
    j       mock_query_song_name_by_id
    nop

    .section .stub_col_int, "ax"
    j       mock_sqlite3_column_int
    nop

    .section .stub_col_text, "ax"
    j       mock_sqlite3_column_text
    nop

    .section .stub_finalize, "ax"
    j       mock_sqlite3_finalize
    nop

    .section .stub_step, "ax"
    j       mock_sqlite3_step
    nop

    .section .stub_prepare, "ax"
    j       mock_sqlite3_prepare_v2
    nop
