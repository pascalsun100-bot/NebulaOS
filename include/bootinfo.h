#ifndef NEBULA_BOOTINFO_H
#define NEBULA_BOOTINFO_H

#include "types.h"

#define BOOTINFO_ADDR 0x5000u
#define BOOTINFO_MAGIC 0x3142454Eu /* 'NEB1' LE */

struct e820_entry {
    u32 base_lo;
    u32 base_hi;
    u32 len_lo;
    u32 len_hi;
    u32 type; /* 1 = Usable RAM, 2 = Reserved, 3 = ACPI Reclaimable */
    u32 acpi_ext;
} __attribute__((packed));

struct boot_info {
    u32 magic;
    u32 e820_count;
    u32 a20_requested; /* 已执行开启流程，不代表已验证线路状态 */
    u32 boot_drive;
    struct e820_entry entries[16];
} __attribute__((packed));

static inline const struct boot_info *get_boot_info(void) {
    return (const struct boot_info *)BOOTINFO_ADDR;
}

/* 计算 BIOS E820 探测到的可用物理内存总容量 (单位 KB) */
u32 boot_e820_usable_kb(void);

#endif
