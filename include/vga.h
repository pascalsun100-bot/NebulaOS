#ifndef NEBULA_VGA_H
#define NEBULA_VGA_H

#include "types.h"

/* 标准 VGA 16 色调色板前景色 */
#define VGA_BLACK   0
#define VGA_BLUE    1
#define VGA_GREEN   2
#define VGA_CYAN    3
#define VGA_RED     4
#define VGA_MAGENTA 5
#define VGA_BROWN   6
#define VGA_LGRAY   7
#define VGA_DGRAY   8
#define VGA_LBLUE   9
#define VGA_LGREEN  10
#define VGA_LCYAN   11
#define VGA_LRED    12
#define VGA_PINK    13
#define VGA_YELLOW  14
#define VGA_WHITE   15

/* 语义色别名 */
#define WHITE  VGA_WHITE
#define CYAN   VGA_LCYAN
#define GREEN  VGA_LGREEN
#define DIM    VGA_DGRAY
#define GOLD   VGA_YELLOW
#define RED    VGA_LRED
#define PURPLE VGA_PINK
#define BLUE   VGA_LBLUE
#define TEXT   VGA_LGRAY

void vga_init(void);
void vga_clear(void);
void vga_clear_all(u8 attr);
void vga_cell(int col, int row, u8 c, u8 attr);
void vga_paint(int col, int row, int width, u8 attr);
void vga_label(int col, int row, const char *s, u8 attr);
void vga_number(int col, int row, u32 n, u8 attr);
void vga_box(int col, int row, int w, int h, u8 attr);

void vga_topbar(const char *left, u32 uptime_sec);
void vga_update_uptime(u32 uptime_sec);
void vga_bar(const char *s);

void vga_newline(void);
void vga_put(char c, u8 color);
void vga_print(const char *s, u8 color);
void vga_line(const char *s, u8 color);
void vga_num(u32 n, u8 color);
void vga_i32(i32 n, u8 color);
void vga_hex(u32 n, u8 color);

int  vga_get_x(void);
int  vga_get_y(void);
void vga_set_xy(int nx, int ny);
void vga_erase_prev(void);
void vga_draw_cursor(int visible);

/* 终端配色主题管理 */
int         vga_set_theme(const char *name);
const char *vga_get_theme_name(void);
u8          vga_text_attr(u8 fg);
void        vga_list_themes(void);

#endif
