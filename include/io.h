#ifndef NEBULA_IO_H
#define NEBULA_IO_H

#include "types.h"

static inline void outb(u16 port, u8 v) {
    asm volatile("outb %0, %1" : : "a"(v), "Nd"(port));
}

static inline u8 inb(u16 port) {
    u8 v;
    asm volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static inline void outw(u16 port, u16 v) {
    asm volatile("outw %0, %1" : : "a"(v), "Nd"(port));
}

static inline u16 inw(u16 port) {
    u16 v;
    asm volatile("inw %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static inline void cpu_halt(void) {
    asm volatile("hlt" : : : "memory");
}

static inline void cpu_cli(void) {
    asm volatile("cli" : : : "memory");
}

static inline void cpu_sti(void) {
    asm volatile("sti" : : : "memory");
}

static inline u32 irq_save(void) {
    u32 flags;
    asm volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void irq_restore(u32 flags) {
    asm volatile("pushl %0; popfl" : : "r"(flags) : "memory", "cc");
}

#endif
