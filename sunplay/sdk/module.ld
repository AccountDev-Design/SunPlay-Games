/* Modulo .spx: dos segmentos que se cargan por separado. Las direcciones son arbitrarias, pero
   lejanas entre si para que ninguna referencia se confunda de segmento. */
ENTRY(_sp_start)
PHDRS { big PT_LOAD FLAGS(7); fast PT_LOAD FLAGS(7); }
__global_pointer$ = 0;  /* gp es del sistema: el modulo no lo usa (se enlaza con --no-relax) */
SPX_BIG = DEFINED(SPX_BIG_BASE) ? SPX_BIG_BASE : 0x10000000;
SPX_FAST = DEFINED(SPX_FAST_BASE) ? SPX_FAST_BASE : 0x30000000;
SECTIONS {
  . = SPX_BIG;
  .text : { *(.text .text.*) } :big
  .rodata : { . = ALIGN(16); *(.rodata .rodata.* .srodata .srodata.*) } :big
  .init_array : { . = ALIGN(4); __init_array_start = .; KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array)) __init_array_end = .; } :big
  .got : { *(.got .got.plt) } :big
  .frio : { *(.frio .frio.*) } :big   /* tablas que se escriben, pero de tarde en tarde: core/include/gp4/frio.h */
  . = SPX_FAST;
  .fast : { . = ALIGN(128); *(.iram1 .iram1.*) . = ALIGN(16); } :fast
  .data : { *(.data .data.* .sdata .sdata.*) . = ALIGN(16); } :fast
  .bss (NOLOAD) : { . = ALIGN(16); *(.bss .bss.* .sbss .sbss.* COMMON) . = ALIGN(16); } :fast
  /DISCARD/ : { *(.eh_frame .eh_frame.* .gcc_except_table .gcc_except_table.* .comment .note .note.* .tdata .tbss) }
}
