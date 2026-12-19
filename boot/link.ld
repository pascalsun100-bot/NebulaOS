ENTRY(entry)
PHDRS { text PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS {
  . = 0x10000;
  .text : { *(.entry) *(.text*) } :text
  .rodata : { *(.rodata*) } :text
  .data : { *(.data*) } :data
  .bss : { __bss_start = .; *(.bss*) *(COMMON) __bss_end = .; } :data
  ASSERT(__bss_end < 0x38000, "Kernel overlaps heap pool at 0x38000")
  /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
}
