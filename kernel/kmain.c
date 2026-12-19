/* 内核主入口 kmain 与 BootInfo E820 辅助解析 */
#include "types.h"
#include "bootinfo.h"
#include "vga.h"
#include "idt.h"
#include "sched.h"
#include "mem.h"
#include "fs.h"
#include "shell.h"

u32 boot_e820_usable_kb(void) {
    const struct boot_info *bi = get_boot_info();
    if (bi->magic != BOOTINFO_MAGIC || bi->e820_count == 0) {
        return 0;
    }
    u32 count = bi->e820_count;
    if (count > 16) count = 16;
    u32 kb = 0;
    for (u32 i = 0; i < count; i++) {
        if (bi->entries[i].type == 1u) {
            /* 仅使用右移 10 位避免 32 位下无 libgcc 时的 64 位除法 */
            u32 entry_kb = (bi->entries[i].len_lo >> 10) | (bi->entries[i].len_hi << 22);
            kb += entry_kb;
        }
    }
    return kb;
}

void kmain(void) {
    vga_init();
    mem_init();
    fs_init();
    sched_init();
    idt_init();

    vga_topbar("NEBULA OS v" NEBULA_VERSION "   /   x86-32", 0);
    splash_screen();
    home_screen();
    shell_run();
}
