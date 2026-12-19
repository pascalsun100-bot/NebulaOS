/* NebulaOS 交互式内核终端 (Shell)、开机启动界面与命令分发器 */
#include "shell.h"
#include "types.h"
#include "io.h"
#include "vga.h"
#include "keyboard.h"
#include "idt.h"
#include "rtc.h"
#include "bootinfo.h"
#include "sched.h"
#include "mem.h"
#include "fs.h"
#include "apps.h"

extern u8 __bss_end[];

#define CMD_BUF_MAX 96
#define HIST_MAX    16

static char history[HIST_MAX][CMD_BUF_MAX];
static int  hist_count = 0;

static const char *const cmd_names[] = {
    "help", "clear", "home", "info", "version", "uptime", "date", "time",
    "echo", "color", "history", "calc", "reboot", "shutdown",
    "ps", "top", "pause", "resume",
    "mem", "alloc", "free",
    "ls", "touch", "write", "cat", "rm", "rename", "cp",
    "snake", "guess", "edit"
};
#define CMD_NAME_COUNT ((int)(sizeof(cmd_names) / sizeof(cmd_names[0])))

static void print_2d(u8 v, u8 color) {
    vga_put((char)('0' + (v / 10)), color);
    vga_put((char)('0' + (v % 10)), color);
}

/* 可跳过的短延时 (基于真实 PIT 100Hz 时钟中断) */
static int wait_ticks_skippable(u32 n) {
    u32 start = ticks;
    while (ticks - start < n) {
        if (kbd_poll() != 0) return 1;
        cpu_halt();
    }
    return 0;
}

static void draw_nebula_logo(int ox, int oy) {
    /* 原创星云与土星环像素 Logo (c=青蓝 b=深蓝 p=紫色 w=亮白 .=星尘) */
    static const char *const art[] = {
        "     .      *    .   ",
        "        cccccc       ",
        "     cccwwwwwwccc  * ",
        "   ccwwwppppppwwwcc  ",
        " wwccppppwwwwppppccww",
        "  wwwccbbbbbbbbccwww ",
        " *   ccbbbbbbbbcc  . ",
        "       cccccccc      ",
        "   .      *     .    "
    };
    for (int r = 0; r < 9; r++) {
        for (int c = 0; art[r][c]; c++) {
            char ch = art[r][c];
            if (ch == ' ') continue;
            u8 glyph = 219;
            u8 col = CYAN;
            if (ch == 'w') { glyph = 219; col = WHITE; }
            else if (ch == 'p') { glyph = 178; col = PURPLE; }
            else if (ch == 'b') { glyph = 177; col = BLUE; }
            else if (ch == 'c') { glyph = 219; col = CYAN; }
            else if (ch == '*') { glyph = '*'; col = WHITE; }
            else if (ch == '.') { glyph = '.'; col = PURPLE; }
            vga_cell(ox + c, oy + r, glyph, col);
        }
    }
}

void splash_screen(void) {
    vga_clear_all(VGA_LGRAY);
    vga_topbar("NEBULA OS v" NEBULA_VERSION "   /   BOOTING", ticks / 100u);
    vga_bar("BOOT    /    Press any key to skip boot animation");

    int skip = 0;
    draw_nebula_logo(4, 3);
    vga_label(29, 4, "N E B U L A   O S     v" NEBULA_VERSION, WHITE);
    vga_label(29, 6, "32-bit x86 Protected Mode Kernel", CYAN);
    vga_label(29, 7, "Initializing hardware & subsystems...", PURPLE);

    if (!skip) skip = wait_ticks_skippable(20);

    const struct boot_info *bi = get_boot_info();
    u32 e820_kb = boot_e820_usable_kb();
    struct rtc_time rt;
    rtc_read(&rt);

    /* 阶段 1 */
    vga_label(29, 9,  "[ OK ] GDT & 32-bit Flat Ring-0 Mode", GREEN);
    vga_label(29, 10, "[ OK ] IDT + 8259A PIC + PIT (100 Hz)", GREEN);
    vga_label(29, 11, "[ OK ] PS/2 Keyboard & VGA 80x25 Text", GREEN);
    if (!skip) skip = wait_ticks_skippable(20);

    /* 阶段 2: 真实硬件探测结果 */
    vga_label(29, 12, "[ OK ] BIOS E820 RAM:", GREEN);
    vga_set_xy(51, 12);
    if (e820_kb > 0) {
        vga_num(e820_kb / 1024u, WHITE);
        vga_print(" MB (", CYAN);
        vga_num(bi->e820_count, CYAN);
        vga_print(" maps A20=", CYAN);
        vga_print(bi->a20_requested ? "REQ)" : "--)", CYAN);
    } else {
        vga_print("Fallback low-mem", GOLD);
    }

    vga_label(29, 13, "[ OK ] CMOS RTC:", GREEN);
    vga_set_xy(46, 13);
    vga_num(rt.year, WHITE); vga_put('-', TEXT);
    print_2d(rt.month, WHITE); vga_put('-', TEXT);
    print_2d(rt.day, WHITE); vga_put(' ', TEXT);
    print_2d(rt.hour, CYAN); vga_put(':', TEXT);
    print_2d(rt.minute, CYAN); vga_put(':', TEXT);
    print_2d(rt.second, CYAN);
    if (!skip) skip = wait_ticks_skippable(20);

    /* 阶段 3: 内核子系统 */
    vga_label(29, 14, "[ OK ] Scheduler: 4 Ring-0 Threads", GREEN);
    vga_label(29, 15, "[ OK ] Heap Pool: 224 KB + 32-Slot RAMFS", GREEN);

    /* 启动进度条动画 */
    vga_label(4, 18, "Loading Nebula Shell:", TEXT);
    vga_box(4, 19, 72, 3, CYAN);
    for (int i = 0; i < 68; i++) {
        vga_cell(6 + i, 20, 219, (i % 3 == 0) ? PURPLE : CYAN);
        if (!skip && (i % 4 == 0)) {
            skip = wait_ticks_skippable(2);
        }
    }
    if (!skip) wait_ticks_skippable(15);
    kbd_flush();
}

void home_screen(void) {
    vga_clear();
    vga_topbar("NEBULA OS v" NEBULA_VERSION "   /   x86-32", ticks / 100u);
    draw_nebula_logo(4, 2);

    vga_label(29, 3,  "N E B U L A   O S     v" NEBULA_VERSION, WHITE);
    vga_label(29, 5,  "Welcome to NebulaOS Interactive Kernel", CYAN);
    vga_label(29, 7,  "Architecture : x86 32-bit Protected Mode", TEXT);
    vga_label(29, 8,  "Scheduler    : 4 Threads / 100 Hz RR", TEXT);
    vga_label(29, 9,  "Heap Pool    : 224 KB @ 0x38000-0x6FFFF", TEXT);
    vga_label(29, 10, "Storage      : Volatile RAMFS (32 slots)", GOLD);

    vga_label(4, 13, "QUICK DEMO COMMANDS", PURPLE);
    vga_label(4, 14, "help", CYAN);    vga_label(14, 14, "List all commands (Tab to autocomplete, Up/Down history)", TEXT);
    vga_label(4, 15, "top / ps", CYAN);vga_label(14, 15, "Live thread monitor & pause/resume kernel workers", TEXT);
    vga_label(4, 16, "mem", CYAN);     vga_label(14, 16, "BIOS E820 RAM & 224 KB heap allocator (alloc / free)", TEXT);
    vga_label(4, 17, "ls / cat", CYAN);vga_label(14, 17, "Volatile RAM files (touch, write, cp, rename, rm)", TEXT);
    vga_label(4, 18, "snake", CYAN);   vga_label(14, 18, "Play Snake / guess (number game) / edit (text editor)", TEXT);
    vga_set_xy(2, 20);
}

/* 参数分词：返回下一个非空词，原地写 '\0' */
static char *next_token(char **p) {
    while (**p && is_space(**p)) (*p)++;
    char *s = *p;
    while (**p && !is_space(**p)) (*p)++;
    if (**p) *(*p)++ = 0;
    while (**p && is_space(**p)) (*p)++;
    return s;
}

static int ensure_no_extra(char *p) {
    while (*p && is_space(*p)) p++;
    if (*p) {
        vga_print("Error: unexpected extra argument: ", RED);
        vga_line(p, GOLD);
        return 0;
    }
    return 1;
}

/* ---------------- 安全整数表达式计算器 (calc) ---------------- */
struct calc_ctx {
    const char *p;
    int err; /* 0=ok, 1=syntax, 2=div0, 3=overflow */
};

static i32 calc_expr(struct calc_ctx *c);

static void calc_skip(struct calc_ctx *c) {
    while (*c->p && is_space(*c->p)) c->p++;
}

static int safe_add(i32 a, i32 b, i32 *out) {
    if ((b > 0 && a > 2147483647 - b) || (b < 0 && a < (-2147483647 - 1) - b)) return 0;
    *out = a + b;
    return 1;
}

static int safe_sub(i32 a, i32 b, i32 *out) {
    if ((b < 0 && a > 2147483647 + b) || (b > 0 && a < (-2147483647 - 1) + b)) return 0;
    *out = a - b;
    return 1;
}

static int safe_mul(i32 a, i32 b, i32 *out) {
    /* 先让编译器判断乘积是否可表示，避免先发生有符号溢出。 */
    return !__builtin_mul_overflow(a, b, out);
}

static i32 calc_factor(struct calc_ctx *c) {
    calc_skip(c);
    if (c->err) return 0;
    if (*c->p == '+') { c->p++; return calc_factor(c); }
    if (*c->p == '-') {
        c->p++;
        i32 v = calc_factor(c);
        if (!c->err && v == (-2147483647 - 1)) { c->err = 3; return 0; }
        return -v;
    }
    if (*c->p == '(') {
        c->p++;
        i32 v = calc_expr(c);
        calc_skip(c);
        if (*c->p != ')') { if (!c->err) c->err = 1; return 0; }
        c->p++;
        return v;
    }
    if (!is_digit(*c->p)) {
        c->err = 1;
        return 0;
    }
    u32 acc = 0;
    while (is_digit(*c->p)) {
        u32 d = (u32)(*c->p - '0');
        if (acc > (2147483647u - d) / 10u) { c->err = 3; return 0; }
        acc = acc * 10u + d;
        c->p++;
    }
    return (i32)acc;
}

static i32 calc_term(struct calc_ctx *c) {
    i32 v = calc_factor(c);
    while (!c->err) {
        calc_skip(c);
        char op = *c->p;
        if (op != '*' && op != '/' && op != '%') break;
        c->p++;
        i32 r = calc_factor(c);
        if (c->err) break;
        if (op == '*') {
            if (!safe_mul(v, r, &v)) { c->err = 3; break; }
        } else {
            if (r == 0) { c->err = 2; break; }
            if (v == (-2147483647 - 1) && r == -1) { c->err = 3; break; }
            v = (op == '/') ? (v / r) : (v % r);
        }
    }
    return v;
}

static i32 calc_expr(struct calc_ctx *c) {
    i32 v = calc_term(c);
    while (!c->err) {
        calc_skip(c);
        char op = *c->p;
        if (op != '+' && op != '-') break;
        c->p++;
        i32 r = calc_term(c);
        if (c->err) break;
        if (op == '+') {
            if (!safe_add(v, r, &v)) { c->err = 3; break; }
        } else {
            if (!safe_sub(v, r, &v)) { c->err = 3; break; }
        }
    }
    return v;
}

static void cmd_calc(const char *expr) {
    while (*expr && is_space(*expr)) expr++;
    if (!*expr) {
        vga_line("Usage: calc <expr>   e.g. calc (12 + 8) * 3 / 2", GOLD);
        return;
    }
    struct calc_ctx ctx = {expr, 0};
    i32 res = calc_expr(&ctx);
    calc_skip(&ctx);
    if (!ctx.err && *ctx.p != 0) ctx.err = 1;

    if (ctx.err == 2) {
        vga_line("Error: division or modulo by zero.", RED);
    } else if (ctx.err == 3) {
        vga_line("Error: 32-bit signed integer overflow.", RED);
    } else if (ctx.err == 1) {
        vga_line("Error: invalid expression syntax.", RED);
    } else {
        vga_print("= ", CYAN);
        vga_i32(res, WHITE);
        vga_newline();
    }
}

/* ---------------- 电源控制 (reboot / shutdown) ---------------- */
static void do_reboot(void) {
    vga_line("Rebooting system via 8042 keyboard controller...", GOLD);
    cpu_cli();
    for (int i = 0; i < 10000; i++) {
        if ((inb(0x64) & 0x02) == 0) break;
    }
    outb(0x64, 0xFE);
    /* Triple-fault 兜底复位 */
    struct { u16 limit; u32 base; } __attribute__((packed)) null_idtr = {0, 0};
    asm volatile("lidt %0; int $3" : : "m"(null_idtr));
    for (;;) cpu_halt();
}

static void do_shutdown(void) {
    vga_line("Sending ACPI poweroff signal to virtual machine...", GOLD);
    cpu_cli();
    outw(0x604,  0x2000); /* QEMU (newer PIIX4 / Q35) */
    outw(0xB004, 0x2000); /* Bochs / older QEMU */
    outw(0x4004, 0x3400); /* VirtualBox */
    vga_line("VM did not power off automatically. It is safe to close the VM.", CYAN);
    for (;;) cpu_halt();
}

static void cmd_help(void) {
    vga_line("SYSTEM", CYAN);
    vga_line("  help      all commands       clear     clear screen      home      welcome", TEXT);
    vga_line("  info      kernel & hw info   version   OS version        uptime    run time", TEXT);
    vga_line("  date      CMOS RTC date      time      CMOS RTC time     echo TXT  print text", TEXT);
    vga_line("  color [T] terminal theme     history   command history   calc EXP  math eval", TEXT);
    vga_line("  reboot    restart VM         shutdown  power off supported VM", TEXT);
    vga_line("THREADS (Ring-0 Round-Robin)", CYAN);
    vga_line("  ps        thread table       top       live monitor      pause ID / resume ID", TEXT);
    vga_line("MEMORY (224 KB Managed Pool @ 0x38000-0x6FFFF)", CYAN);
    vga_line("  mem       E820 + heap map    alloc N [TAG]               free ID_OR_ADDR", TEXT);
    vga_line("RAM FILES (Volatile: lost on reboot!)", CYAN);
    vga_line("  ls        list files         touch F   empty file        cat F     read file", TEXT);
    vga_line("  write [-a] F TXT             rm F      delete            rename A B / cp A B", TEXT);
    vga_line("APPS", CYAN);
    vga_line("  snake     Snake game         guess     1-100 number game edit F    text editor", TEXT);
}

static void cmd_info(void) {
    const struct boot_info *bi = get_boot_info();
    u32 e820_kb = boot_e820_usable_kb();
    vga_line("NebulaOS v" NEBULA_VERSION " (" NEBULA_BUILD_TAG ", Ring 0)", CYAN);
    vga_print("  Kernel Image + BSS : ", TEXT);
    vga_hex(0x10000u, WHITE); vga_print(" - ", TEXT); vga_hex((u32)__bss_end, WHITE); vga_newline();
    vga_print("  Managed Heap Pool  : ", TEXT);
    vga_hex(HEAP_START, WHITE); vga_print(" - ", TEXT); vga_hex(HEAP_END - 1u, WHITE);
    vga_line(" (224 KB)", GOLD);
    vga_print("  Shell Stack        : ", TEXT);
    vga_line("0x00070000 - 0x00080000 (64 KB)", WHITE);
    vga_print("  BIOS E820 RAM      : ", TEXT);
    vga_num(e820_kb, GREEN); vga_print(" KB  (", TEXT);
    vga_num(bi->e820_count, CYAN); vga_print(" regions, A20=", TEXT);
    vga_line(bi->a20_requested ? "REQ)" : "--)", CYAN);
    vga_line("  Timer / Input      : PIT 8253 ~100 Hz (IRQ0) | PS/2 KBD (IRQ1) | VGA 80x25", TEXT);
    vga_line("  Threads / Storage  : 4 shared-memory kernel threads | Volatile RAMFS", TEXT);
}

static void execute_command(char *line_buf) {
    char *p = line_buf;
    char *cmd = next_token(&p);
    if (!*cmd) return;

    if (str_eq(cmd, "help")) {
        if (ensure_no_extra(p)) cmd_help();
    } else if (str_eq(cmd, "clear")) {
        if (ensure_no_extra(p)) vga_clear();
    } else if (str_eq(cmd, "home")) {
        if (ensure_no_extra(p)) home_screen();
    } else if (str_eq(cmd, "info")) {
        if (ensure_no_extra(p)) cmd_info();
    } else if (str_eq(cmd, "version")) {
        if (ensure_no_extra(p)) {
            vga_line("NebulaOS " NEBULA_VERSION " (" NEBULA_BUILD_TAG ")", CYAN);
        }
    } else if (str_eq(cmd, "uptime")) {
        if (ensure_no_extra(p)) {
            u32 t = ticks;
            u32 sec = t / 100u;
            u32 h = sec / 3600u;
            u32 m = (sec % 3600u) / 60u;
            u32 s = sec % 60u;
            vga_print("Uptime: ", TEXT);
            print_2d((u8)h, CYAN); vga_put(':', TEXT);
            print_2d((u8)m, CYAN); vga_put(':', TEXT);
            print_2d((u8)s, CYAN);
            vga_print("  (", TEXT);
            vga_num(sec, WHITE);
            vga_print(" s, ", TEXT);
            vga_num(t, DIM);
            vga_line(" ticks @ 100Hz)", TEXT);
        }
    } else if (str_eq(cmd, "date")) {
        if (ensure_no_extra(p)) {
            struct rtc_time rt;
            rtc_read(&rt);
            vga_print("RTC Date: ", TEXT);
            vga_num(rt.year, WHITE); vga_put('-', TEXT);
            print_2d(rt.month, WHITE); vga_put('-', TEXT);
            print_2d(rt.day, WHITE);
            vga_newline();
        }
    } else if (str_eq(cmd, "time")) {
        if (ensure_no_extra(p)) {
            struct rtc_time rt;
            rtc_read(&rt);
            vga_print("RTC Time: ", TEXT);
            print_2d(rt.hour, CYAN); vga_put(':', TEXT);
            print_2d(rt.minute, CYAN); vga_put(':', TEXT);
            print_2d(rt.second, CYAN);
            vga_newline();
        }
    } else if (str_eq(cmd, "echo")) {
        vga_line(p, WHITE);
    } else if (str_eq(cmd, "color")) {
        char *arg = next_token(&p);
        if (!*arg) {
            vga_print("Current theme: ", TEXT);
            vga_line(vga_get_theme_name(), GREEN);
            vga_list_themes();
            vga_line("Usage: color <theme>", DIM);
        } else if (ensure_no_extra(p)) {
            if (vga_set_theme(arg)) {
                vga_clear();
                vga_topbar("NEBULA OS v" NEBULA_VERSION "   /   x86-32", ticks / 100u);
                vga_print("Theme switched to ", GREEN);
                vga_line(vga_get_theme_name(), WHITE);
            } else {
                vga_line("Unknown theme.", RED);
                vga_list_themes();
            }
        }
    } else if (str_eq(cmd, "history")) {
        if (ensure_no_extra(p)) {
            if (hist_count == 0) {
                vga_line("History is empty.", DIM);
            } else {
                for (int i = 0; i < hist_count; i++) {
                    vga_print("  ", TEXT);
                    vga_num((u32)(i + 1), CYAN);
                    vga_print("  ", TEXT);
                    vga_line(history[i], WHITE);
                }
            }
        }
    } else if (str_eq(cmd, "calc")) {
        cmd_calc(p);
    } else if (str_eq(cmd, "reboot")) {
        if (ensure_no_extra(p)) do_reboot();
    } else if (str_eq(cmd, "shutdown")) {
        if (ensure_no_extra(p)) do_shutdown();
    } else if (str_eq(cmd, "ps")) {
        if (ensure_no_extra(p)) sched_ps();
    } else if (str_eq(cmd, "top")) {
        if (ensure_no_extra(p)) sched_top();
    } else if (str_eq(cmd, "pause") || str_eq(cmd, "resume")) {
        int is_pause = str_eq(cmd, "pause");
        char *arg = next_token(&p);
        u32 tid = 0;
        if (!*arg || !ensure_no_extra(p) || !parse_u32(arg, &tid)) {
            vga_print("Usage: ", GOLD);
            vga_print(cmd, WHITE);
            vga_line(" <tid>   (use ps to list TIDs)", GOLD);
            return;
        }
        int rc = is_pause ? sched_pause(tid) : sched_resume(tid);
        if (rc == -1) {
            vga_line("Error: invalid TID. Valid range is 0..3.", RED);
        } else if (rc == -2) {
            vga_line("[PROTECTED] Cannot pause main shell thread (TID 0).", RED);
        } else if (rc == 1) {
            vga_line(is_pause ? "Thread is already paused." : "Thread is already active.", GOLD);
        } else {
            vga_print("Thread ", GREEN);
            vga_num(tid, CYAN);
            vga_line(is_pause ? " paused." : " resumed.", GREEN);
        }
    } else if (str_eq(cmd, "mem")) {
        if (ensure_no_extra(p)) mem_print_info();
    } else if (str_eq(cmd, "alloc")) {
        char *sz_str = next_token(&p);
        char *tag = next_token(&p);
        u32 sz = 0;
        if (!*sz_str || !ensure_no_extra(p) || !parse_u32(sz_str, &sz) || sz == 0) {
            vga_line("Usage: alloc <bytes> [tag]", GOLD);
            return;
        }
        u32 id = 0;
        void *ptr = mem_alloc(sz, tag, &id);
        if (!ptr) {
            vga_line("Error: allocation failed (out of pool space or too large).", RED);
        } else {
            vga_print("Allocated block #", GREEN);
            vga_num(id, CYAN);
            vga_print(" (", TEXT);
            vga_num(sz, WHITE);
            vga_print(" B) at ", TEXT);
            vga_hex((u32)ptr, WHITE);
            vga_newline();
        }
    } else if (str_eq(cmd, "free")) {
        char *arg = next_token(&p);
        if (!*arg || !ensure_no_extra(p)) {
            vga_line("Usage: free <block_id | 0xAddress>", GOLD);
            return;
        }
        int rc = -1;
        u32 val = 0;
        if (arg[0] == '0' && (arg[1] == 'x' || arg[1] == 'X')) {
            if (!parse_hex32(arg, &val)) {
                vga_line("Error: invalid hex address.", RED);
                return;
            }
            rc = mem_free_addr(val);
        } else {
            if (!parse_u32(arg, &val) || val == 0) {
                vga_line("Error: invalid block ID.", RED);
                return;
            }
            rc = mem_free_by_id(val);
        }
        if (rc == 0) {
            vga_line("Freed block and coalesced adjacent free space.", GREEN);
        } else if (rc == -2) {
            vga_line("Error: double-free prevented (block is already free).", RED);
        } else {
            vga_line("Error: invalid block ID or protected/unmanaged address.", RED);
        }
    } else if (str_eq(cmd, "ls")) {
        if (ensure_no_extra(p)) fs_ls();
    } else if (str_eq(cmd, "touch")) {
        char *name = next_token(&p);
        if (!*name || !ensure_no_extra(p)) {
            vga_line("Usage: touch <filename>", GOLD);
        } else {
            fs_touch(name);
        }
    } else if (str_eq(cmd, "write")) {
        int append = 0;
        char *arg1 = next_token(&p);
        char *name = arg1;
        if (str_eq(arg1, "-a")) {
            append = 1;
            name = next_token(&p);
        }
        if (!*name || !*p) {
            vga_line("Usage: write [-a] <filename> <text>", GOLD);
        } else if (fs_write(name, p, append) == 0) {
            vga_print("Saved RAM file ", GREEN);
            vga_print(name, WHITE);
            vga_line(" (volatile, lost on reboot).", GOLD);
        }
    } else if (str_eq(cmd, "cat")) {
        char *name = next_token(&p);
        if (!*name || !ensure_no_extra(p)) vga_line("Usage: cat <filename>", GOLD);
        else fs_cat(name);
    } else if (str_eq(cmd, "rm")) {
        char *name = next_token(&p);
        if (!*name || !ensure_no_extra(p)) vga_line("Usage: rm <filename>", GOLD);
        else fs_rm(name);
    } else if (str_eq(cmd, "rename")) {
        char *a = next_token(&p);
        char *b = next_token(&p);
        if (!*a || !*b || !ensure_no_extra(p)) vga_line("Usage: rename <old> <new>", GOLD);
        else fs_rename(a, b);
    } else if (str_eq(cmd, "cp")) {
        char *a = next_token(&p);
        char *b = next_token(&p);
        if (!*a || !*b || !ensure_no_extra(p)) vga_line("Usage: cp <src> <dst>", GOLD);
        else fs_cp(a, b);
    } else if (str_eq(cmd, "snake")) {
        if (ensure_no_extra(p)) app_snake();
    } else if (str_eq(cmd, "guess")) {
        if (ensure_no_extra(p)) app_guess();
    } else if (str_eq(cmd, "edit")) {
        char *name = next_token(&p);
        if (!*name || !ensure_no_extra(p)) vga_line("Usage: edit <filename>", GOLD);
        else app_editor(name);
    } else {
        vga_print("Unknown command: ", GOLD);
        vga_print(cmd, WHITE);
        vga_line(". Type 'help' or press Tab.", GOLD);
    }
}

static void history_push(const char *cmd) {
    if (!*cmd) return;
    if (hist_count > 0 && str_eq(history[hist_count - 1], cmd)) return;
    if (hist_count < HIST_MAX) {
        str_ncopy(history[hist_count++], cmd, CMD_BUF_MAX);
    } else {
        for (int i = 1; i < HIST_MAX; i++) {
            str_copy(history[i - 1], history[i]);
        }
        str_ncopy(history[HIST_MAX - 1], cmd, CMD_BUF_MAX);
    }
}

static void erase_input_visual(int *n) {
    while (*n > 0) {
        (*n)--;
        vga_erase_prev();
    }
}

static void set_input_buffer(char *buf, int *n, const char *src) {
    erase_input_visual(n);
    int i = 0;
    while (src[i] && i < CMD_BUF_MAX - 1) {
        buf[i] = src[i];
        vga_put(src[i], WHITE);
        i++;
    }
    buf[i] = 0;
    *n = i;
}

static void handle_tab(char *buf, int *n) {
    buf[*n] = 0;
    /* 仅在输入单个命令词（无空格）时自动补全 */
    for (int i = 0; i < *n; i++) {
        if (buf[i] == ' ') return;
    }

    int matches[CMD_NAME_COUNT];
    int mcount = 0;
    for (int i = 0; i < CMD_NAME_COUNT; i++) {
        if (str_starts(cmd_names[i], buf)) {
            matches[mcount++] = i;
        }
    }
    if (mcount == 0) return;

    if (mcount == 1) {
        set_input_buffer(buf, n, cmd_names[matches[0]]);
        if (*n < CMD_BUF_MAX - 1) {
            buf[(*n)++] = ' ';
            buf[*n] = 0;
            vga_put(' ', WHITE);
        }
        return;
    }

    /* 多个候选时计算最长公共前缀并打印候选列表 */
    int lcp = str_len(cmd_names[matches[0]]);
    for (int k = 1; k < mcount; k++) {
        int j = 0;
        const char *a = cmd_names[matches[0]];
        const char *b = cmd_names[matches[k]];
        while (j < lcp && a[j] && a[j] == b[j]) j++;
        lcp = j;
    }
    if (lcp > *n) {
        char tmp[CMD_BUF_MAX];
        str_ncopy(tmp, cmd_names[matches[0]], lcp + 1);
        set_input_buffer(buf, n, tmp);
        return;
    }

    vga_newline();
    for (int k = 0; k < mcount; k++) {
        vga_print("  ", TEXT);
        vga_print(cmd_names[matches[k]], CYAN);
    }
    vga_newline();
    vga_print("nebula> ", GREEN);
    for (int i = 0; i < *n; i++) vga_put(buf[i], WHITE);
}

void shell_run(void) {
    char buf[CMD_BUF_MAX];
    char draft[CMD_BUF_MAX];

    for (;;) {
        vga_bar("SHELL   /   Tab autocomplete   Up/Down history   help commands   Esc clear");
        vga_print("nebula> ", GREEN);

        int n = 0;
        int hist_pos = hist_count;
        buf[0] = 0;
        draft[0] = 0;

        for (;;) {
            vga_draw_cursor(1);
            u8 c = kbd_wait();
            vga_draw_cursor(0);

            if (c == KEY_ENTER) break;
            if (c == KEY_ESC || c == KEY_CTRL_U) {
                erase_input_visual(&n);
                buf[0] = 0;
                hist_pos = hist_count;
            } else if (c == KEY_CTRL_C) {
                vga_print("^C", RED);
                n = 0;
                buf[0] = 0;
                break;
            } else if (c == KEY_CTRL_L) {
                vga_clear();
                vga_print("nebula> ", GREEN);
                for (int i = 0; i < n; i++) vga_put(buf[i], WHITE);
            } else if (c == KEY_BS) {
                if (n > 0) {
                    n--;
                    buf[n] = 0;
                    vga_erase_prev();
                }
            } else if (c == KEY_TAB) {
                handle_tab(buf, &n);
            } else if (c == KEY_UP) {
                if (hist_count > 0 && hist_pos > 0) {
                    if (hist_pos == hist_count) {
                        buf[n] = 0;
                        str_copy(draft, buf);
                    }
                    hist_pos--;
                    set_input_buffer(buf, &n, history[hist_pos]);
                }
            } else if (c == KEY_DOWN) {
                if (hist_pos < hist_count) {
                    hist_pos++;
                    if (hist_pos == hist_count) {
                        set_input_buffer(buf, &n, draft);
                    } else {
                        set_input_buffer(buf, &n, history[hist_pos]);
                    }
                }
            } else if (c >= 32 && c < 127) {
                /* 保证输入行不超过可用宽度 (76 - 8 = 68 chars 左右可换行，上限 CMD_BUF_MAX-1) */
                if (n < 66) {
                    buf[n++] = (char)c;
                    buf[n] = 0;
                    vga_put((char)c, WHITE);
                }
            }
        }

        buf[n] = 0;
        vga_newline();
        if (n > 0) {
            history_push(buf);
            execute_command(buf);
        }
    }
}
