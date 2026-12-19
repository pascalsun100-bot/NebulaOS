/* 抢占式内核线程轮转调度器 (Round-Robin)
 * 4 个 Ring-0 内核线程共享同一平坦地址空间：
 *   TID 0: shell    (主交互线程，受保护禁止 pause)
 *   TID 1: worker-a (后台工作线程 A，累加真实工作循环计数并 hlt 节能等待中断)
 *   TID 2: worker-b (后台工作线程 B)
 *   TID 3: watchdog (心跳统计线程)
 * 每个工作线程拥有独立 8 KB 内核栈，初始栈帧伪造 pushal(8个u32) + iret(EIP,CS,EFLAGS)。
 */
#include "sched.h"
#include "idt.h"
#include "io.h"
#include "vga.h"
#include "keyboard.h"

#define WORKER_STACK_WORDS 2048

static struct thread tasks[MAX_THREADS];
static u32 worker_stacks[MAX_THREADS - 1][WORKER_STACK_WORDS] __attribute__((aligned(16)));
static volatile u32 current_tid = 0;

static void worker_entry(void) {
    u32 id = current_tid;
    for (;;) {
        tasks[id].work++;
        cpu_halt(); /* 休眠直到下一次中断唤醒，不空转消耗宿主 CPU */
    }
}

void sched_init(void) {
    static const char *const names[MAX_THREADS] = {
        "shell", "worker-a", "worker-b", "watchdog"
    };
    for (u32 i = 0; i < MAX_THREADS; i++) {
        tasks[i].tid = i;
        tasks[i].name = names[i];
        tasks[i].state = (i == 0) ? THREAD_RUNNING : THREAD_READY;
        tasks[i].slices = (i == 0) ? 1u : 0u;
        tasks[i].work = 0;
        tasks[i].last_tick = 0;
        tasks[i].protected_flag = (i == 0) ? 1u : 0u;

        if (i == 0) {
            tasks[i].stack_base = 0x70000u;
            tasks[i].stack_size = 0x10000u;
            tasks[i].sp = 0;
            continue;
        }

        u32 *top = worker_stacks[i - 1] + WORKER_STACK_WORDS;
        tasks[i].stack_base = (u32)worker_stacks[i - 1];
        tasks[i].stack_size = WORKER_STACK_WORDS * 4u;

        /* 构造 iret 帧: EFLAGS (IF=1 -> 0x202), CS (0x08), EIP (worker_entry) */
        *--top = 0x202u;
        *--top = 0x08u;
        *--top = (u32)worker_entry;
        /* 构造 pushal 帧 (8 个通用寄存器) */
        for (int r = 0; r < 8; r++) {
            *--top = 0u;
        }
        tasks[i].sp = top;
    }
    current_tid = 0;
}

u32 *schedule(u32 *sp) {
    ticks++;
    tasks[current_tid].sp = sp;
    if (tasks[current_tid].state == THREAD_RUNNING) {
        tasks[current_tid].state = THREAD_READY;
    }

    u32 next = current_tid;
    for (u32 step = 0; step < MAX_THREADS; step++) {
        next = (next + 1u) % MAX_THREADS;
        if (tasks[next].state != THREAD_PAUSED) {
            break;
        }
    }

    current_tid = next;
    if (tasks[current_tid].state != THREAD_PAUSED) {
        tasks[current_tid].state = THREAD_RUNNING;
    }
    tasks[current_tid].slices++;
    tasks[current_tid].last_tick = ticks;

    if (ticks % 100u == 0u) {
        vga_update_uptime(ticks / 100u);
    }

    outb(0x20, 0x20);
    return tasks[current_tid].sp;
}

u32 sched_count(void) { return MAX_THREADS; }

const struct thread *sched_get(u32 tid) {
    if (tid >= MAX_THREADS) return NULL;
    return &tasks[tid];
}

int sched_pause(u32 tid) {
    if (tid >= MAX_THREADS) return -1;
    if (tasks[tid].protected_flag) return -2;
    u32 f = irq_save();
    int already = (tasks[tid].state == THREAD_PAUSED);
    tasks[tid].state = THREAD_PAUSED;
    irq_restore(f);
    return already ? 1 : 0;
}

int sched_resume(u32 tid) {
    if (tid >= MAX_THREADS) return -1;
    u32 f = irq_save();
    int already = (tasks[tid].state != THREAD_PAUSED);
    if (!already) tasks[tid].state = THREAD_READY;
    irq_restore(f);
    return already ? 1 : 0;
}

static const char *state_str(u32 st) {
    if (st == THREAD_RUNNING) return "RUNNING";
    if (st == THREAD_READY)   return "READY  ";
    return "PAUSED ";
}

static u8 state_color(u32 st) {
    if (st == THREAD_RUNNING) return GREEN;
    if (st == THREAD_READY)   return CYAN;
    return RED;
}

void sched_ps(void) {
    vga_line("KERNEL THREADS (Shared Ring-0 Address Space, 100 Hz Round-Robin)", CYAN);
    vga_line("  TID  NAME       STATE    SLICES      WORK         STACK", DIM);
    for (u32 i = 0; i < MAX_THREADS; i++) {
        u32 f = irq_save();
        struct thread snap = tasks[i];
        irq_restore(f);

        vga_print("  ", TEXT);
        vga_num(snap.tid, CYAN);
        vga_print("    ", TEXT);
        vga_print(snap.name, WHITE);
        int pad = 11 - str_len(snap.name);
        while (pad-- > 0) vga_put(' ', TEXT);

        vga_print(state_str(snap.state), state_color(snap.state));
        vga_print("  ", TEXT);
        vga_num(snap.slices, WHITE);
        vga_print("       ", TEXT);
        if (i == 0) vga_print("--", DIM);
        else vga_num(snap.work, CYAN);
        vga_print("       ", TEXT);
        vga_hex((u32)snap.sp, DIM);
        if (snap.protected_flag) vga_print(" [PROTECTED]", GOLD);
        vga_newline();
    }
    vga_line("Note: SLICES = actual scheduler dispatches, NOT CPU utilization %.", DIM);
}

void sched_top(void) {
    vga_clear();
    vga_label(3, 2, "NEBULA THREAD MONITOR (LIVE)", CYAN);
    vga_label(47, 2, "ROUND-ROBIN  ~10 ms / SLICE", TEXT);
    vga_label(3, 4, "TID   NAME        STATE     SLICES      SL/s   WORK        ACTIVITY", DIM);
    vga_label(3, 18, "1/2/3: Toggle worker-a/b/watchdog   0: Protected test   Q/Esc: Exit", GOLD);
    vga_label(3, 20, "Threads share Ring-0 memory. SLICES = dispatch count (not CPU %).", TEXT);
    vga_bar("TOP    /    1,2,3 toggle workers     0 test shell protection     Q or Esc exit");

    u32 prev_slices[MAX_THREADS] = {0};
    u32 rate[MAX_THREADS] = {0};
    u32 last_rate_tick = ticks;

    for (u32 i = 0; i < MAX_THREADS; i++) {
        prev_slices[i] = tasks[i].slices;
    }

    for (;;) {
        if (ticks - last_rate_tick >= 100u) {
            for (u32 i = 0; i < MAX_THREADS; i++) {
                u32 cur = tasks[i].slices;
                rate[i] = cur - prev_slices[i];
                prev_slices[i] = cur;
            }
            last_rate_tick = ticks;
        }

        for (u32 i = 0; i < MAX_THREADS; i++) {
            int row = 6 + (int)i * 3;
            u32 f = irq_save();
            struct thread snap = tasks[i];
            irq_restore(f);

            vga_paint(3, row, 74, vga_text_attr(TEXT));
            vga_number(3, row, snap.tid, vga_text_attr(CYAN));
            vga_label(9, row, snap.name, vga_text_attr(WHITE));
            vga_label(21, row, state_str(snap.state), vga_text_attr(state_color(snap.state)));
            vga_number(31, row, snap.slices, vga_text_attr(WHITE));
            vga_number(43, row, rate[i], vga_text_attr(GOLD));
            if (i == 0) {
                vga_label(50, row, "--", vga_text_attr(DIM));
            } else {
                vga_number(50, row, snap.work, vga_text_attr(CYAN));
            }

            vga_label(62, row, "............", vga_text_attr(DIM));
            int pos = (int)((snap.slices / 4u) % 12u);
            vga_cell(62 + pos, row, 219, vga_text_attr(snap.state == THREAD_PAUSED ? RED : CYAN));
        }

        u8 c = kbd_poll();
        if (c == 'q' || c == 'Q' || c == KEY_ESC) break;
        if (c == '0') {
            vga_label(3, 16, "[PROTECTED] TID 0 (shell) cannot be paused!                 ", vga_text_attr(RED));
        } else if (c >= '1' && c <= '3') {
            u32 tid = (u32)(c - '0');
            if (tasks[tid].state == THREAD_PAUSED) sched_resume(tid);
            else sched_pause(tid);
            vga_paint(3, 16, 68, vga_text_attr(TEXT));
        }
        cpu_halt();
    }
    vga_clear();
}
