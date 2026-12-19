#ifndef NEBULA_TYPES_H
#define NEBULA_TYPES_H

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef unsigned long long u64;
typedef signed int     i32;

#define NULL ((void *)0)
#define NEBULA_VERSION "2.0.2"
#define NEBULA_BUILD_TAG "x86-32 Protected Mode"

static inline int str_eq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static inline int str_len(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

static inline void str_copy(char *dst, const char *src) {
    while ((*dst++ = *src++)) {}
}

static inline void str_ncopy(char *dst, const char *src, int max_len) {
    int i = 0;
    if (max_len <= 0) return;
    while (i < max_len - 1 && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static inline int str_starts(const char *s, const char *prefix) {
    while (*prefix) {
        if (*s++ != *prefix++) return 0;
    }
    return 1;
}

static inline void mem_set(void *dst, u8 val, u32 n) {
    u8 *p = (u8 *)dst;
    for (u32 i = 0; i < n; i++) p[i] = val;
}

static inline void mem_copy(void *dst, const void *src, u32 n) {
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    for (u32 i = 0; i < n; i++) d[i] = s[i];
}

static inline int is_digit(char c) {
    return c >= '0' && c <= '9';
}

static inline int is_space(char c) {
    return c == ' ' || c == '\t';
}

/* 解析十进制无符号整数，成功返回 1，失败返回 0 */
static inline int parse_u32(const char *s, u32 *out) {
    if (!s || !*s) return 0;
    u32 v = 0;
    while (*s) {
        if (!is_digit(*s)) return 0;
        u32 d = (u32)(*s - '0');
        if (v > (0xFFFFFFFFu - d) / 10u) return 0;
        v = v * 10u + d;
        s++;
    }
    *out = v;
    return 1;
}

/* 解析十六进制无符号整数 (支持 0x 前缀) */
static inline int parse_hex32(const char *s, u32 *out) {
    if (!s || !*s) return 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    if (!*s) return 0;
    u32 v = 0;
    while (*s) {
        u32 d;
        char c = *s++;
        if (c >= '0' && c <= '9') d = (u32)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (u32)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (u32)(c - 'A' + 10);
        else return 0;
        if (v > 0x0FFFFFFFu) return 0;
        v = (v << 4) | d;
    }
    *out = v;
    return 1;
}

#endif
