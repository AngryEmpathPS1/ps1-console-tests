/* cartrom/rom.ld - our cart boot ROM: the image as the CPU sees it, uncached (KSEG1).
 * Header at BF000000h (crt.s), code from BF000100h, constants after it. No data and no BSS: nothing would initialise
 * them before Pre-Boot runs (tools/cartbuild.js refuses an image that has either). */
OUTPUT_ARCH(mips)
ENTRY(pre_entry)
SECTIONS
{
  . = 0xBF000000;
  .header : { KEEP(*(.header)) }
  . = 0xBF000100;
  .text : { *(.text.entry) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) *(.sdata*) }
  .bss : { *(.bss*) *(.sbss*) *(COMMON) }
  /DISCARD/ : { *(.comment) *(.MIPS.abiflags) *(.reginfo) *(.pdr) *(.gnu.attributes) *(.note*) *(.mdebug*) }
}
