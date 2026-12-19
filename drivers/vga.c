/* VGA 80x25 文本模式驱动
 * 直接操作物理地址 0xB8000 处的显存。每个字符占 2 字节：[低字节 ASCII][高字节 属性(背景4位|前景4位)]。
 * 第 0 行为顶部状态栏，第 24 行为底部提示栏，第 1..23 行为滚动终端区域。
 */
#include "vga.h"
#include "io.h"

static volatile u16 *const video = (volatile u16 *)0xB8000;
static int cur_x = 2;
static int cur_y = 2;

struct vga_theme {
    const char *name;
    u8 bg;       /* 终端区域背景色 (0..7) */
    u8 fg_base;  /* 默认文本前景色 */
    u8 bar_bg;   /* 状态栏属性 */
    u8 bar_fg;
};

static const struct vga_theme themes[] = {
    {"nebula",  VGA_BLACK, VGA_LGRAY, 0x17, 0x1F},
    {"cyan",    VGA_BLACK, VGA_LCYAN, 0x30, 0x3F},
    {"green",   VGA_BLACK, VGA_LGREEN,0x20, 0x2F},
    {"amber",   VGA_BLACK, VGA_YELLOW,0x60, 0x6F},
    {"classic", VGA_BLUE,  VGA_WHITE, 0x70, 0x7F},
};
static int active_theme = 0;

u8 vga_text_attr(u8 fg) {
    u8 bg = themes[active_theme].bg;
    if (fg == TEXT) fg = themes[active_theme].fg_base;
    if ((fg & 0x0F) == bg && bg != VGA_BLACK) fg = WHITE;
    return (u8)((bg << 4) | (fg & 0x0F));
}

void vga_init(void) {
    /* 禁用硬件闪烁光标，改用软件控制光标位置 */
    outb(0x3D4, 10);
    outb(0x3D5, 0x20);
    vga_clear_all(vga_text_attr(TEXT));
}

void vga_cell(int col, int row, u8 c, u8 attr) {
    if ((u32)col < 80u && (u32)row < 25u) {
        video[row * 80 + col] = (u16)c | ((u16)attr << 8);
    }
}

void vga_paint(int col, int row, int width, u8 attr) {
    while (width-- > 0) {
        vga_cell(col++, row, ' ', attr);
    }
}

void vga_label(int col, int row, const char *s, u8 attr) {
    while (*s) {
        vga_cell(col++, row, (u8)*s++, attr);
    }
}

static char *fmt_u32(u32 n, char *end) {
    *--end = 0;
    do {
        *--end = (char)('0' + (n % 10u));
        n /= 10u;
    } while (n);
    return end;
}

void vga_number(int col, int row, u32 n, u8 attr) {
    char buf[12];
    vga_label(col, row, fmt_u32(n, buf + 12), attr);
}

void vga_box(int col, int row, int w, int h, u8 attr) {
    if (w < 2 || h < 2) return;
    vga_cell(col, row, 218, attr);
    vga_cell(col + w - 1, row, 191, attr);
    vga_cell(col, row + h - 1, 192, attr);
    vga_cell(col + w - 1, row + h - 1, 217, attr);
    for (int i = 1; i < w - 1; i++) {
        vga_cell(col + i, row, 196, attr);
        vga_cell(col + i, row + h - 1, 196, attr);
    }
    for (int j = 1; j < h - 1; j++) {
        vga_cell(col, row + j, 179, attr);
        vga_cell(col + w - 1, row + j, 179, attr);
    }
}

void vga_clear_all(u8 attr) {
    for (int r = 0; r < 25; r++) {
        vga_paint(0, r, 80, attr);
    }
    cur_x = 2;
    cur_y = 2;
}

void vga_clear(void) {
    u8 attr = vga_text_attr(TEXT);
    for (int r = 1; r < 24; r++) {
        vga_paint(0, r, 80, attr);
    }
    cur_x = 2;
    cur_y = 2;
}

void vga_topbar(const char *left, u32 uptime_sec) {
    u8 bg = themes[active_theme].bar_bg;
    u8 fg = themes[active_theme].bar_fg;
    vga_paint(0, 0, 80, bg);
    vga_label(2, 0, left, fg);
    vga_label(56, 0, "UPTIME (s)", fg);
    vga_update_uptime(uptime_sec);
}

void vga_update_uptime(u32 uptime_sec) {
    u8 fg = themes[active_theme].bar_fg;
    vga_paint(68, 0, 10, themes[active_theme].bar_bg);
    vga_number(68, 0, uptime_sec, fg);
}

void vga_bar(const char *s) {
    vga_paint(0, 24, 80, themes[active_theme].bar_bg);
    vga_label(2, 24, s, themes[active_theme].bar_fg);
}

void vga_newline(void) {
    cur_x = 2;
    if (++cur_y < 23) return;
    /* 滚动第 1..22 行：将第 2..22 行上移一行并清空第 22 行 */
    for (int i = 80; i < 22 * 80; i++) {
        video[i] = video[i + 80];
    }
    cur_y = 22;
    vga_paint(0, cur_y, 80, vga_text_attr(TEXT));
}

void vga_put(char c, u8 color) {
    if (c == '\n') {
        vga_newline();
        return;
    }
    if (c == '\r') {
        cur_x = 2;
        return;
    }
    if (cur_x >= 78) {
        vga_newline();
    }
    vga_cell(cur_x++, cur_y, (u8)c, vga_text_attr(color));
}

void vga_print(const char *s, u8 color) {
    while (*s) {
        vga_put(*s++, color);
    }
}

void vga_line(const char *s, u8 color) {
    vga_print(s, color);
    vga_newline();
}

void vga_num(u32 n, u8 color) {
    char buf[12];
    vga_print(fmt_u32(n, buf + 12), color);
}

void vga_i32(i32 n, u8 color) {
    if (n < 0) {
        vga_put('-', color);
        u32 mag = (u32)(-(n + 1)) + 1u;
        vga_num(mag, color);
    } else {
        vga_num((u32)n, color);
    }
}

void vga_hex(u32 n, u8 color) {
    static const char hex[] = "0123456789ABCDEF";
    char buf[11];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 8; i++) {
        buf[2 + i] = hex[(n >> ((7 - i) * 4)) & 0xF];
    }
    buf[10] = 0;
    vga_print(buf, color);
}

int vga_get_x(void) { return cur_x; }
int vga_get_y(void) { return cur_y; }
void vga_set_xy(int nx, int ny) {
    if (nx >= 0 && nx < 80) cur_x = nx;
    if (ny >= 1 && ny < 23) cur_y = ny;
}

void vga_erase_prev(void) {
    if (cur_x > 2) {
        cur_x--;
        vga_cell(cur_x, cur_y, ' ', vga_text_attr(TEXT));
    }
}

void vga_draw_cursor(int visible) {
    vga_cell(cur_x, cur_y, visible ? '_' : ' ', vga_text_attr(visible ? WHITE : TEXT));
}

int vga_set_theme(const char *name) {
    int count = (int)(sizeof(themes) / sizeof(themes[0]));
    for (int i = 0; i < count; i++) {
        if (str_eq(themes[i].name, name)) {
            active_theme = i;
            return 1;
        }
    }
    return 0;
}

const char *vga_get_theme_name(void) {
    return themes[active_theme].name;
}

void vga_list_themes(void) {
    int count = (int)(sizeof(themes) / sizeof(themes[0]));
    vga_print("Available themes: ", TEXT);
    for (int i = 0; i < count; i++) {
        vga_print(themes[i].name, i == active_theme ? GREEN : CYAN);
        if (i + 1 < count) vga_print("  ", TEXT);
    }
    vga_newline();
}
