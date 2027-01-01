SECTIONS {
  .text base_t : { *crt.o(.text) *(.text .text.* .gnu.linkonce.t.*) *(.rodata .rodata.* .gnu.linkonce.r.*) . = ALIGN(4); eh_start = .; KEEP(*(.eh_frame)) LONG(0) *(.gcc_except_table .gcc_except_table.*) . = ALIGN(4); init_a = .; KEEP(*(SORT(.init_array.*) .init_array)) KEEP(*(.ctors)) init_b = .; . = ALIGN(4); etext = .; }
  .data base_d + 0 : { data_a = .; *(.data .data.* .gnu.linkonce.d.*) . = ALIGN(4); }
  .bss base_b + 0 : { __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); }
  /DISCARD/ : { *(.comment) *(.note*) *(.fini*) *(.dtors) *(.init) }
}
