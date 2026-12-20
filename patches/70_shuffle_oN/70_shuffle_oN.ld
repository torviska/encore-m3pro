OUTPUT_ARCH(mips)
ENTRY(generate_random_idx)
PROVIDE(time   = 0x00ac7c00);
PROVIDE(srand  = 0x00ac6c50);
PROVIDE(malloc = 0x00ac7c70);
PROVIDE(rand   = 0x00ac80f0);
SECTIONS
{
  . = 0x00463e4c;
  .text : ALIGN(4) SUBALIGN(4) { *(.text) *(.text.*) }
  /DISCARD/ : { *(.comment) *(.note*) *(.pdr) *(.reginfo) *(.MIPS.abiflags) *(.mdebug*) *(.data*) *(.bss*) *(.got*) *(.rodata*) }
  ASSERT(SIZEOF(.text) <= 0x1a0, "generate_random_idx replacement exceeds 416-byte original window!")
}
