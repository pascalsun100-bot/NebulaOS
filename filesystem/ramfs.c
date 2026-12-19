/* 易失性内存文件系统 (RAMFS)
 * 所有文件均存储在内核静态内存池中（32 个槽位，每文件最长 511 字节），
 * 不涉及磁盘持久化，系统重启或关机后所有文件将丢失。
 */
#include "fs.h"
#include "vga.h"

struct ram_file {
    char name[RAMFS_NAME_MAX + 1];
    char data[RAMFS_DATA_MAX + 1];
    u16  size;
    u8   used;
};

static struct ram_file files[RAMFS_MAX_FILES];

void fs_init(void) {
    mem_set(files, 0, sizeof(files));
    /* 创建一份只读说明样本，方便初次演示 ls / cat */
    fs_write("readme.txt", "Welcome to NebulaOS RAMFS! Files reside in RAM and vanish on reboot.", 0);
}

static struct ram_file *find_file(const char *name) {
    if (!name || !*name) return NULL;
    for (int i = 0; i < RAMFS_MAX_FILES; i++) {
        if (files[i].used && str_eq(files[i].name, name)) {
            return &files[i];
        }
    }
    return NULL;
}

static struct ram_file *find_free_slot(void) {
    for (int i = 0; i < RAMFS_MAX_FILES; i++) {
        if (!files[i].used) return &files[i];
    }
    return NULL;
}

static int valid_name(const char *name) {
    if (!name || !*name) {
        vga_line("Error: filename cannot be empty.", RED);
        return 0;
    }
    if (str_len(name) > RAMFS_NAME_MAX) {
        vga_print("Error: filename exceeds ", RED);
        vga_num(RAMFS_NAME_MAX, GOLD);
        vga_line(" characters.", RED);
        return 0;
    }
    return 1;
}

u32 fs_used_slots(void) {
    u32 n = 0;
    for (int i = 0; i < RAMFS_MAX_FILES; i++) {
        if (files[i].used) n++;
    }
    return n;
}

u32 fs_used_bytes(void) {
    u32 b = 0;
    for (int i = 0; i < RAMFS_MAX_FILES; i++) {
        if (files[i].used) b += files[i].size;
    }
    return b;
}

void fs_ls(void) {
    vga_line("RAMFS DIRECTORY  [VOLATILE: data is stored in RAM and lost on reboot]", GOLD);
    u32 used = 0;
    for (int i = 0; i < RAMFS_MAX_FILES; i++) {
        if (!files[i].used) continue;
        used++;
        vga_print("  ", TEXT);
        vga_print(files[i].name, WHITE);
        int pad = 26 - str_len(files[i].name);
        while (pad-- > 0) vga_put(' ', TEXT);
        vga_num(files[i].size, CYAN);
        vga_line(" B", TEXT);
    }
    if (used == 0) {
        vga_line("  (empty)", DIM);
    }
    vga_print("  Slots: ", TEXT);
    vga_num(used, WHITE);
    vga_print(" / ", TEXT);
    vga_num(RAMFS_MAX_FILES, WHITE);
    vga_print("   Data: ", TEXT);
    vga_num(fs_used_bytes(), CYAN);
    vga_print(" / ", TEXT);
    vga_num(RAMFS_MAX_FILES * RAMFS_DATA_MAX, TEXT);
    vga_line(" B", TEXT);
}

int fs_touch(const char *name) {
    if (!valid_name(name)) return -1;
    if (find_file(name)) {
        vga_line("Error: file already exists.", RED);
        return -1;
    }
    struct ram_file *f = find_free_slot();
    if (!f) {
        vga_line("Error: RAMFS storage full (32 slots). Use rm to free space.", RED);
        return -1;
    }
    f->used = 1;
    f->size = 0;
    str_ncopy(f->name, name, RAMFS_NAME_MAX + 1);
    f->data[0] = 0;
    vga_print("Created empty RAM file: ", GREEN);
    vga_line(f->name, WHITE);
    return 0;
}

int fs_write(const char *name, const char *data, int append) {
    if (!valid_name(name)) return -1;
    if (!data) data = "";
    int dlen = str_len(data);
    struct ram_file *f = find_file(name);
    if (!f) {
        f = find_free_slot();
        if (!f) {
            vga_line("Error: RAMFS storage full (32 slots). Use rm to free space.", RED);
            return -1;
        }
        f->used = 1;
        f->size = 0;
        f->data[0] = 0;
        str_ncopy(f->name, name, RAMFS_NAME_MAX + 1);
    }

    int base = append ? (int)f->size : 0;
    if (base + dlen > RAMFS_DATA_MAX) {
        vga_print("Error: content exceeds max file size (", RED);
        vga_num(RAMFS_DATA_MAX, GOLD);
        vga_line(" bytes).", RED);
        return -1;
    }
    mem_copy(f->data + base, data, (u32)dlen);
    f->size = (u16)(base + dlen);
    f->data[f->size] = 0;
    return 0;
}

int fs_cat(const char *name) {
    if (!valid_name(name)) return -1;
    struct ram_file *f = find_file(name);
    if (!f) {
        vga_line("Error: file not found. Use ls to list files.", RED);
        return -1;
    }
    if (f->size == 0) {
        vga_line("(empty file)", DIM);
    } else {
        vga_line(f->data, WHITE);
    }
    return 0;
}

int fs_rm(const char *name) {
    if (!valid_name(name)) return -1;
    struct ram_file *f = find_file(name);
    if (!f) {
        vga_line("Error: file not found. Use ls to list files.", RED);
        return -1;
    }
    mem_set(f, 0, sizeof(*f));
    vga_line("File removed from RAMFS.", GREEN);
    return 0;
}

int fs_rename(const char *old_name, const char *new_name) {
    if (!valid_name(old_name) || !valid_name(new_name)) return -1;
    if (str_eq(old_name, new_name)) {
        vga_line("Error: source and destination names are identical.", GOLD);
        return -1;
    }
    struct ram_file *src = find_file(old_name);
    if (!src) {
        vga_line("Error: source file not found.", RED);
        return -1;
    }
    if (find_file(new_name)) {
        vga_line("Error: destination filename already exists.", RED);
        return -1;
    }
    str_ncopy(src->name, new_name, RAMFS_NAME_MAX + 1);
    vga_print("Renamed to ", GREEN);
    vga_line(src->name, WHITE);
    return 0;
}

int fs_cp(const char *src_name, const char *dst_name) {
    if (!valid_name(src_name) || !valid_name(dst_name)) return -1;
    if (str_eq(src_name, dst_name)) {
        vga_line("Error: source and destination names are identical.", GOLD);
        return -1;
    }
    struct ram_file *src = find_file(src_name);
    if (!src) {
        vga_line("Error: source file not found.", RED);
        return -1;
    }
    if (find_file(dst_name)) {
        vga_line("Error: destination file already exists.", RED);
        return -1;
    }
    struct ram_file *dst = find_free_slot();
    if (!dst) {
        vga_line("Error: RAMFS storage full (32 slots).", RED);
        return -1;
    }
    dst->used = 1;
    dst->size = src->size;
    str_ncopy(dst->name, dst_name, RAMFS_NAME_MAX + 1);
    mem_copy(dst->data, src->data, (u32)src->size + 1u);
    vga_print("Copied ", GREEN);
    vga_num(dst->size, CYAN);
    vga_line(" bytes in RAMFS.", GREEN);
    return 0;
}

int fs_read_buf(const char *name, char *out, int max_len) {
    struct ram_file *f = find_file(name);
    if (!f || max_len <= 0) return -1;
    int n = (int)f->size;
    if (n >= max_len) n = max_len - 1;
    mem_copy(out, f->data, (u32)n);
    out[n] = 0;
    return n;
}
