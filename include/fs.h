#ifndef NEBULA_FS_H
#define NEBULA_FS_H

#include "types.h"

#define RAMFS_MAX_FILES 32
#define RAMFS_NAME_MAX  23
#define RAMFS_DATA_MAX  511

void fs_init(void);
void fs_ls(void);
int  fs_touch(const char *name);
int  fs_write(const char *name, const char *data, int append);
int  fs_cat(const char *name);
int  fs_rm(const char *name);
int  fs_rename(const char *old_name, const char *new_name);
int  fs_cp(const char *src_name, const char *dst_name);
int  fs_read_buf(const char *name, char *out, int max_len);

u32  fs_used_slots(void);
u32  fs_used_bytes(void);

#endif
