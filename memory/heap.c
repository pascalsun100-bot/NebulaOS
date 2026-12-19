/* 动态内存分配器 (First-Fit + 相邻空闲块合并)
 * 使用实测安全可用的常规内存区 0x00038000 - 0x0006FFFF (共 224 KB = 229376 B)。
 * 严格位于内核 BSS 段之上、Shell 栈 (0x70000 - 0x80000) 之下。
 * 注意：该 224 KB 为受管内核堆内存池容量，并非整机物理内存容量。
 */
#include "mem.h"
#include "bootinfo.h"
#include "io.h"
#include "vga.h"

#define MEM_MAGIC 0x4E424C41u /* 'NBLA' */
#define MIN_SPLIT_PAYLOAD 16u

struct mem_block {
    u32 magic;
    u32 size;
    u32 used;
    u32 id;
    char tag[24];
    struct mem_block *next;
    struct mem_block *prev;
}; /* 48 字节，16 字节对齐 */

extern u8 __bss_end[];

static struct mem_block *heap_head = NULL;
static u32 next_alloc_id = 1;

void mem_init(void) {
    heap_head = (struct mem_block *)HEAP_START;
    heap_head->magic = MEM_MAGIC;
    heap_head->size  = HEAP_SIZE - (u32)sizeof(struct mem_block);
    heap_head->used  = 0;
    heap_head->id    = 0;
    mem_set(heap_head->tag, 0, sizeof(heap_head->tag));
    heap_head->next  = NULL;
    heap_head->prev  = NULL;
    next_alloc_id = 1;
}

static u32 align16(u32 v) {
    return (v + 15u) & ~15u;
}

void *mem_alloc(u32 size, const char *tag, u32 *out_id) {
    if (size == 0 || size > HEAP_SIZE) return NULL;
    u32 need = align16(size);
    if (need < size) return NULL;

    u32 f = irq_save();
    struct mem_block *cur = heap_head;
    while (cur) {
        if (cur->magic != MEM_MAGIC) {
            irq_restore(f);
            return NULL;
        }
        if (!cur->used && cur->size >= need) {
            u32 hdr = (u32)sizeof(struct mem_block);
            if (cur->size >= need + hdr + MIN_SPLIT_PAYLOAD) {
                struct mem_block *rem = (struct mem_block *)((u32)cur + hdr + need);
                rem->magic = MEM_MAGIC;
                rem->size  = cur->size - need - hdr;
                rem->used  = 0;
                rem->id    = 0;
                mem_set(rem->tag, 0, sizeof(rem->tag));
                rem->prev  = cur;
                rem->next  = cur->next;
                if (cur->next) cur->next->prev = rem;
                cur->next  = rem;
                cur->size  = need;
            }
            cur->used = 1;
            cur->id   = next_alloc_id++;
            str_ncopy(cur->tag, (tag && *tag) ? tag : "user", sizeof(cur->tag));
            if (out_id) *out_id = cur->id;
            void *ptr = (void *)((u32)cur + hdr);
            irq_restore(f);
            return ptr;
        }
        cur = cur->next;
    }
    irq_restore(f);
    return NULL;
}

static void coalesce_around(struct mem_block *blk) {
    u32 hdr = (u32)sizeof(struct mem_block);
    if (blk->next && blk->next->magic == MEM_MAGIC && !blk->next->used) {
        struct mem_block *nx = blk->next;
        blk->size += hdr + nx->size;
        blk->next  = nx->next;
        if (nx->next) nx->next->prev = blk;
        nx->magic = 0;
    }
    if (blk->prev && blk->prev->magic == MEM_MAGIC && !blk->prev->used) {
        struct mem_block *pv = blk->prev;
        pv->size += hdr + blk->size;
        pv->next  = blk->next;
        if (blk->next) blk->next->prev = pv;
        blk->magic = 0;
    }
}

int mem_free_addr(u32 addr) {
    if (addr < HEAP_START + (u32)sizeof(struct mem_block) || addr >= HEAP_END) {
        return -1; /* 非法地址（可能指向内核、栈或保留区） */
    }
    u32 f = irq_save();
    u32 hdr = (u32)sizeof(struct mem_block);
    struct mem_block *cur = heap_head;
    while (cur) {
        if (cur->magic != MEM_MAGIC) { irq_restore(f); return -1; }
        if ((u32)cur + hdr == addr) {
            if (!cur->used) { irq_restore(f); return -2; } /* 防止重复释放 */
            cur->used = 0;
            cur->id   = 0;
            mem_set(cur->tag, 0, sizeof(cur->tag));
            coalesce_around(cur);
            irq_restore(f);
            return 0;
        }
        cur = cur->next;
    }
    irq_restore(f);
    return -1;
}

int mem_free_by_id(u32 id) {
    if (id == 0) return -1;
    u32 f = irq_save();
    struct mem_block *cur = heap_head;
    while (cur) {
        if (cur->magic != MEM_MAGIC) { irq_restore(f); return -1; }
        if (cur->id == id) {
            if (!cur->used) { irq_restore(f); return -2; }
            cur->used = 0;
            cur->id   = 0;
            mem_set(cur->tag, 0, sizeof(cur->tag));
            coalesce_around(cur);
            irq_restore(f);
            return 0;
        }
        cur = cur->next;
    }
    irq_restore(f);
    return -1;
}

u32 mem_used_bytes(void) {
    u32 sum = 0;
    for (struct mem_block *c = heap_head; c; c = c->next) {
        if (c->used) sum += c->size + (u32)sizeof(struct mem_block);
    }
    return sum;
}

u32 mem_free_bytes(void) {
    u32 sum = 0;
    for (struct mem_block *c = heap_head; c; c = c->next) {
        if (!c->used) sum += c->size;
    }
    return sum;
}

u32 mem_block_count(void) {
    u32 n = 0;
    for (struct mem_block *c = heap_head; c; c = c->next) n++;
    return n;
}

void mem_print_info(void) {
    u32 e820_kb = boot_e820_usable_kb();
    const struct boot_info *bi = get_boot_info();

    vga_line("MEMORY OVERVIEW", CYAN);
    vga_print("  BIOS E820 Usable RAM : ", TEXT);
    if (e820_kb > 0) {
        vga_num(e820_kb, WHITE);
        vga_print(" KB (", TEXT);
        vga_num(e820_kb / 1024u, CYAN);
        vga_print(" MB, ", TEXT);
        vga_num(bi->e820_count, TEXT);
        vga_line(" regions)", TEXT);
    } else {
        vga_line("Unavailable", GOLD);
    }

    vga_print("  Kernel Image + BSS   : ", TEXT);
    vga_hex(0x10000u, WHITE);
    vga_print(" - ", TEXT);
    vga_hex((u32)__bss_end, WHITE);
    vga_print(" (", TEXT);
    vga_num(((u32)__bss_end - 0x10000u), CYAN);
    vga_line(" B)", TEXT);

    vga_print("  Managed Heap Pool    : ", TEXT);
    vga_hex(HEAP_START, WHITE);
    vga_print(" - ", TEXT);
    vga_hex(HEAP_END - 1u, WHITE);
    vga_print(" (", TEXT);
    vga_num(HEAP_SIZE / 1024u, GOLD);
    vga_line(" KB, not total RAM)", GOLD);

    u32 used_b = mem_used_bytes();
    u32 free_b = mem_free_bytes();
    vga_print("  Pool Used / Free     : ", TEXT);
    vga_num(used_b, RED);
    vga_print(" B used  /  ", TEXT);
    vga_num(free_b, GREEN);
    vga_print(" B free  (", TEXT);
    vga_num(mem_block_count(), WHITE);
    vga_line(" blocks)", TEXT);

    /* 52 格可视化块分布条 (#=已占用 .=空闲) */
    vga_print("  Pool Map [", TEXT);
    char bar[53];
    u8 bar_col[53];
    for (int i = 0; i < 52; i++) { bar[i] = '.'; bar_col[i] = GREEN; }
    bar[52] = 0;
    for (struct mem_block *c = heap_head; c; c = c->next) {
        /* 同一格可能跨越多个块。只要有已占用部分就着色，避免被后续空闲块盖掉。 */
        if (!c->used) continue;
        u32 off = (u32)c - HEAP_START;
        u32 span = c->size + (u32)sizeof(struct mem_block);
        int s_idx = (int)((off * 52u) / HEAP_SIZE);
        int e_idx = (int)(((off + span) * 52u + HEAP_SIZE - 1u) / HEAP_SIZE);
        if (e_idx <= s_idx) e_idx = s_idx + 1;
        if (e_idx > 52) e_idx = 52;
        for (int k = s_idx; k < e_idx; k++) {
            bar[k] = '#';
            bar_col[k] = RED;
        }
    }
    for (int i = 0; i < 52; i++) vga_put(bar[i], bar_col[i]);
    vga_line("]", TEXT);

    vga_line("  ID   PAYLOAD_ADDR   SIZE(B)    STATE   TAG", DIM);
    int shown = 0;
    for (struct mem_block *c = heap_head; c && shown < 10; c = c->next, shown++) {
        vga_print("  ", TEXT);
        if (c->used) {
            vga_num(c->id, CYAN);
            vga_print(c->id < 10 ? "    " : "   ", TEXT);
        } else {
            vga_print("--   ", DIM);
        }
        vga_hex((u32)c + (u32)sizeof(struct mem_block), WHITE);
        vga_print("     ", TEXT);
        vga_num(c->size, WHITE);
        vga_print(c->size < 1000 ? "        " : c->size < 10000 ? "       " : c->size < 100000 ? "      " : "     ", TEXT);
        vga_print(c->used ? "USED" : "FREE", c->used ? RED : GREEN);
        vga_print("    ", TEXT);
        vga_line(c->used ? c->tag : "-", c->used ? GOLD : DIM);
    }
}
