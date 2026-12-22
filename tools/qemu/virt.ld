/* Mapa minimo para "qemu-system-riscv32 -M virt": todo en RAM. */
ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 256M }
SECTIONS {
  .text : { KEEP(*(.text.start)) *(.text .text.*) *(.iram1 .iram1.*) } > RAM
  .rodata : { *(.rodata .rodata.* .srodata .srodata.*) } > RAM
  .eh_frame : { KEEP(*(.eh_frame)) } > RAM
  .gcc_except_table : { *(.gcc_except_table .gcc_except_table.*) } > RAM
  .init_array : { __init_array_start = .; KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array)) __init_array_end = .; } > RAM
  .data : { . = ALIGN(16); __global_pointer$ = . + 0x800; *(.data .data.* .sdata .sdata.*) } > RAM
  .bss (NOLOAD) : { . = ALIGN(16); __bss_start = .; *(.bss .bss.* .sbss .sbss.* COMMON) . = ALIGN(16); __bss_end = .; } > RAM
  . = ALIGN(16); __heap_start = .;
  __stack_top = ORIGIN(RAM) + LENGTH(RAM);
}
