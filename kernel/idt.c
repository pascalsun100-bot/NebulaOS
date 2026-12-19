/* IDT 中断描述符表、8259A PIC 重映射与 PIT 8253 定时器配置
 * 将硬件 IRQ 0..15 重映射到中断向量 32..47，避免与 CPU 异常 0..31 冲突。
 * PIT 通道 0 设置为约 100 Hz (1193182 / 11932 ≈ 100 Hz)，每 10ms 触发一次 IRQ0。
 */
#include "idt.h"
#include "io.h"
#include "vga.h"

extern void irq0(void), irq1(void), trap(void);
extern void isr_div0(void), isr_ud(void), isr_df(void), isr_gp(void), isr_pf(void);

struct idt_gate {
    u16 lo;
    u16 cs;
    u8  zero;
    u8  flags;
    u16 hi;
} __attribute__((packed));

static struct idt_gate idt[256];
volatile u32 ticks = 0;

static void set_gate(int n, void (*fn)(void)) {
    u32 addr = (u32)fn;
    idt[n].lo = (u16)(addr & 0xFFFFu);
    idt[n].cs = 0x08;
    idt[n].zero = 0;
    idt[n].flags = 0x8E; /* Present, DPL=0, 32-bit Interrupt Gate */
    idt[n].hi = (u16)((addr >> 16) & 0xFFFFu);
}

void idt_init(void) {
    for (int i = 0; i < 256; i++) {
        set_gate(i, trap);
    }
    set_gate(0,  isr_div0);
    set_gate(6,  isr_ud);
    set_gate(8,  isr_df);
    set_gate(13, isr_gp);
    set_gate(14, isr_pf);

    set_gate(32, irq0);
    set_gate(33, irq1);

    struct {
        u16 limit;
        u32 base;
    } __attribute__((packed)) idtr = {
        (u16)(sizeof(idt) - 1),
        (u32)idt
    };
    asm volatile("lidt %0" : : "m"(idtr) : "memory");

    /* 重映射主/从 8259A PIC: 主片 IRQ0..7 -> 32..39, 从片 IRQ8..15 -> 40..47 */
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 32);
    outb(0xA1, 40);
    outb(0x21, 4);
    outb(0xA1, 2);
    outb(0x21, 1);
    outb(0xA1, 1);

    /* 仅开放 IRQ0 (PIT) 和 IRQ1 (PS/2 键盘)，屏蔽其余 IRQ */
    outb(0x21, 0xFC);
    outb(0xA1, 0xFF);

    /* 配置 PIT 通道 0 为方式 3 (方波发生器)，分频值 11932 (~100 Hz) */
    u16 divisor = 11932;
    outb(0x43, 0x36);
    outb(0x40, (u8)(divisor & 0xFF));
    outb(0x40, (u8)(divisor >> 8));

    cpu_sti();
}

void panic_fault(u32 vec, u32 eip) {
    cpu_cli();
    vga_paint(2, 11, 76, 0x4F);
    vga_paint(2, 12, 76, 0x4F);
    vga_label(4, 11, "KERNEL FAULT / CPU EXCEPTION   -   Reset VM to recover.", 0x4F);
    vga_label(4, 12, "Vector:", 0x4F);
    vga_number(12, 12, vec, 0x4E);
    vga_label(20, 12, "EIP:", 0x4F);
    static const char hx[] = "0123456789ABCDEF";
    char b[11];
    b[0] = '0'; b[1] = 'x';
    for (int i = 0; i < 8; i++) b[2 + i] = hx[(eip >> ((7 - i) * 4)) & 0xF];
    b[10] = 0;
    vga_label(25, 12, b, 0x4E);
    for (;;) cpu_halt();
}
