/* 32-bit Kernel Entry, Interrupt / Exception Stubs
 * Compiled via gcc -m32 -c (preprocessed, compatible with both ELF and PE/COFF).
 */
.code32
.section .entry,"ax"
.global entry
entry:
    /* 清零 BSS 段，保证未初始化全局变量和静态数组初始为 0 */
    mov $__bss_start,%edi
    mov $__bss_end,%ecx
    sub %edi,%ecx
    xor %eax,%eax
    rep stosb
    call kmain
1:  cli
    hlt
    jmp 1b

.text
.global irq0,irq1,trap,isr_div0,isr_ud,isr_df,isr_gp,isr_pf

/* IRQ0 (PIT 定时器):
 * CPU 已自动压入 EFLAGS、CS、EIP；pushal 保存通用寄存器后，
 * 将当前栈顶 ESP 传入 schedule()，返回值作为下一个线程的新栈顶 ESP。
 */
irq0:
    pushal
    cld
    push %esp
    call schedule
    mov %eax,%esp
    popal
    iret

/* IRQ1 (PS/2 键盘中断) */
irq1:
    pushal
    cld
    call keyboard_isr
    popal
    iret

/* 常见 CPU 异常入口，向 C 层 panic_fault(vector, eip) 传递异常号与故障指令地址 */
isr_div0:
    cli
    pushl $0
    jmp fault_common
isr_ud:
    cli
    pushl $6
    jmp fault_common
isr_df:
    cli
    add $4,%esp
    pushl $8
    jmp fault_common
isr_gp:
    cli
    add $4,%esp
    pushl $13
    jmp fault_common
isr_pf:
    cli
    add $4,%esp
    pushl $14
    jmp fault_common
trap:
    cli
    pushl $255
fault_common:
    /* 栈顶: [vector], [eip], [cs], [eflags] */
    mov 4(%esp),%eax
    push %eax
    mov 4(%esp),%eax
    push %eax
    call panic_fault
    jmp 1b

#ifdef __ELF__
.section .note.GNU-stack,"",@progbits
#endif
