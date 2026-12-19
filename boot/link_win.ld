/* Windows PE/COFF -> flat binary 链接脚本
 * 将 .entry、.text、.rodata、.rdata、.data 合并到连续的 0x10000 段中，
 * 避免 PE 4KB SectionAlignment 导致代码与数据间产生虚拟地址空洞。
 */
ENTRY(entry)
SECTIONS {
  . = 0x10000;
  .text : {
    *(.entry)
    *(.text*)
    *(.rodata*)
    *(.rdata*)
    *(.data*)
  }
  .bss : {
    __bss_start = .;
    *(.bss*)
    *(COMMON)
    __bss_end = .;
  }
  ASSERT(__bss_end < 0x38000, "Kernel overlaps heap pool at 0x38000")
  /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) *(.reloc*) *(.pdata*) *(.xdata*) }
}
