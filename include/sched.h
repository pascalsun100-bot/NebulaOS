#ifndef NEBULA_SCHED_H
#define NEBULA_SCHED_H

#include "types.h"

#define MAX_THREADS 4

enum thread_state {
    THREAD_READY   = 0,
    THREAD_RUNNING = 1,
    THREAD_PAUSED  = 2
};

struct thread {
    u32 *sp;
    u32  tid;
    const char *name;
    volatile u32 state;
    volatile u32 slices;
    volatile u32 work;
    volatile u32 last_tick;
    u32  stack_base;
    u32  stack_size;
    u32  protected_flag; /* 1 = 系统主线程，禁止 pause */
};

void sched_init(void);
u32 *schedule(u32 *sp);

u32  sched_count(void);
const struct thread *sched_get(u32 tid);
int  sched_pause(u32 tid);
int  sched_resume(u32 tid);

void sched_ps(void);
void sched_top(void);

#endif
