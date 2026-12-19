#ifndef NEBULA_IDT_H
#define NEBULA_IDT_H

#include "types.h"

extern volatile u32 ticks;

void idt_init(void);
void panic_fault(u32 vec, u32 eip);

#endif
