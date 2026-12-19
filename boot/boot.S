/* Legacy BIOS El Torito Bootloader for NebulaOS.
 * Loaded by BIOS at 0x7C00 (2048 bytes, boot_load_size=4).
 * Responsibilities:
 *   1. Save boot drive (DL) and initialize VGA 80x25 text mode.
 *   2. Enable A20 address line (BIOS + Fast A20 port 0x92).
 *   3. Query BIOS E820 physical memory map into 0x5000 for kernel inspection.
 *   4. Read 64 CD sectors (128 KB) of kernel binary to 0x10000..0x2FFFF.
 *   5. Install flat 32-bit GDT, enter Protected Mode, jump to 0x10000.
 */
.code16
.section .text
.global _start
_start:
    ljmp $0,$real

/* El Torito Boot Info Table (patched by image.py at offset 8..63) */
.org 8
bi_pvd:    .long 0
image_lba: .long 0
bi_len:    .long 0
bi_csum:   .long 0

.org 64
real:
    cli
    xor %ax,%ax
    mov %ax,%ss
    mov $0x7c00,%sp
    mov %ax,%ds
    mov %ax,%es
    cld
    mov %dl,boot_drive

    /* Reset video mode 03h (80x25 color text) */
    mov $0x0003,%ax
    int $0x10

    /* Enable A20 via BIOS (int 15h AX=2401h) + Fast A20 (port 0x92) */
    mov $0x2401,%ax
    int $0x15
    in $0x92,%al
    test $2,%al
    jnz a20_ok
    or $2,%al
    and $0xfe,%al
    out %al,$0x92
a20_ok:

    /* Write BootInfo header at 0x5000:
     * +0x00: magic 'NEB1' (0x3142454E LE)
     * +0x04: e820_count
     * +0x08: a20_requested (1, not an independent verification)
     * +0x0C: boot_drive
     * +0x10: e820_entries[16] (24 bytes each)
     */
    movl $0x3142454E,0x5000
    movl $0,0x5004
    movl $1,0x5008
    movzbl boot_drive,%eax
    movl %eax,0x500c

    /* Query BIOS E820 memory map */
    xor %ebx,%ebx
    mov $0x5010,%di
e820_loop:
    mov $0xe820,%eax
    mov $24,%ecx
    mov $0x534d4150,%edx
    movl $1,%es:20(%di)
    int $0x15
    jc e820_done
    cmp $0x534d4150,%eax
    jne e820_done
    incl 0x5004
    add $24,%di
    test %ebx,%ebx
    jz e820_done
    cmpl $16,0x5004
    jb e820_loop
e820_done:

    /* Read 64 CD sectors (4 chunks x 16 sectors = 128 KB) starting at image_lba + 1 */
    mov image_lba,%eax
    inc %eax
    mov %eax,sector
    mov $4,%cx
load_loop:
    push %cx
    mov boot_drive,%dl
    mov $packet,%si
    mov $0x42,%ah
    int $0x13
    jc failed
    addw $0x0800,pkt_seg
    addl $16,sector
    adcl $0,sector+4
    pop %cx
    loop load_loop

    /* Switch to 32-bit Protected Mode */
    cli
    xor %ax,%ax
    mov %ax,%ds
    lgdt gdtptr
    mov %cr0,%eax
    or $1,%eax
    mov %eax,%cr0
    ljmpl $8,$pm

failed:
    mov $error,%si
1:  lodsb
    test %al,%al
    jz 2f
    mov $0xe,%ah
    mov $7,%bx
    int $0x10
    jmp 1b
2:  cli
    hlt
    jmp 2b

.code32
pm:
    mov $16,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%fs
    mov %ax,%gs
    mov %ax,%ss
    mov $0x80000,%esp
    cld
    mov $0x10000,%eax
    jmp *%eax

boot_drive: .byte 0
error: .asciz "NebulaOS: BIOS CD read failed. Use Legacy BIOS boot."
.balign 8
packet:
    .byte 16,0
    .word 16
pkt_off:
    .word 0
pkt_seg:
    .word 0x1000
sector:
    .quad 0

.balign 8
gdt:
    .quad 0x0000000000000000
    .quad 0x00cf9a000000ffff
    .quad 0x00cf92000000ffff
gdtptr:
    .word 23
    .long gdt

.org 510
.word 0xaa55
.org 2048
