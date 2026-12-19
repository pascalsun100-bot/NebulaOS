#ifndef NEBULA_MEM_H
#define NEBULA_MEM_H

#include "types.h"

/* 明确界定可用内核堆内存池范围 (224 KB)，位于内核 BSS 之上、Shell 栈之下 */
#define HEAP_START 0x00038000u
#define HEAP_END   0x00070000u
#define HEAP_SIZE  (HEAP_END - HEAP_START)

void  mem_init(void);
void *mem_alloc(u32 size, const char *tag, u32 *out_id);
int   mem_free_addr(u32 addr);
int   mem_free_by_id(u32 id);
void  mem_print_info(void);

u32   mem_used_bytes(void);
u32   mem_free_bytes(void);
u32   mem_block_count(void);

#endif
