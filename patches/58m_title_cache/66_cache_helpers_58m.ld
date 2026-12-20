OUTPUT_ARCH(mips)
ENTRY(fiocache_build)
PROVIDE(malloc = 0x00ac7c70);
PROVIDE(realloc = 0x00ac6ed0);
PROVIDE(get_db = 0x00475018);
PROVIDE(release_db = 0x00476130);
PROVIDE(sqlite3_prepare_v2 = 0x007f6568);
PROVIDE(sqlite3_step = 0x007e0244);
PROVIDE(sqlite3_column_int = 0x007697ac);
PROVIDE(sqlite3_column_text = 0x00792884);
PROVIDE(sqlite3_finalize = 0x007d2d3c);
PROVIDE(safe_release = 0x0053a4c0);
PROVIDE(query_song_name_by_id = 0x005be0c4);
SECTIONS
{
  . = 0x00ac8640;
  .text : ALIGN(16) { *(.text) *(.text.*) *(.rodata) *(.rodata.*) }
  /DISCARD/ : { *(.comment) *(.note*) *(.pdr) *(.reginfo) *(.MIPS.abiflags) *(.mdebug*) *(.data*) *(.bss*) *(.got*) *(.llvm_addrsig) }
  ASSERT(SIZEOF(.text) <= 0x9a0, "58M helper blob exceeds audited RX capacity (leaving >=32B for trampoline)")
}
