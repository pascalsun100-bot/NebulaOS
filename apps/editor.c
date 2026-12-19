/* 简易 RAMFS 文本编辑器 (edit <filename>)
 * 支持单行/多行文本编辑 (换行使用 \n 或 Enter)，Ctrl+S 保存到 RAMFS，Esc 放弃退出。
 */
#include "apps.h"
#include "fs.h"
#include "vga.h"
#include "keyboard.h"

static char edit_buf[RAMFS_DATA_MAX + 1];

static void redraw_editor(const char *filename, int len) {
    vga_clear();
    vga_label(2, 2, "NEBULA RAMFS EDITOR  -  File:", CYAN);
    vga_label(32, 2, filename, WHITE);
    vga_label(58, 2, "Bytes:", TEXT);
    vga_number(65, 2, (u32)len, GOLD);
    vga_label(69, 2, "/511", DIM);
    vga_box(2, 3, 76, 18, vga_text_attr(CYAN));
    vga_bar("EDITOR    /    Type text    Enter newline    Ctrl+S save & exit    Esc discard");

    int col = 4, row = 4;
    for (int i = 0; i < len && row < 20; i++) {
        char ch = edit_buf[i];
        if (ch == '\n') {
            col = 4;
            row++;
        } else {
            vga_cell(col++, row, (u8)ch, vga_text_attr(WHITE));
            if (col >= 76) {
                col = 4;
                row++;
            }
        }
    }
    if (row < 20) {
        vga_cell(col, row, '_', vga_text_attr(GREEN));
    }
}

void app_editor(const char *filename) {
    if (!filename || !*filename || str_len(filename) > RAMFS_NAME_MAX) {
        vga_line("Usage: edit <filename>  (max 23 chars)", GOLD);
        return;
    }

    int len = fs_read_buf(filename, edit_buf, sizeof(edit_buf));
    if (len < 0) {
        len = 0;
        edit_buf[0] = 0;
    }

    redraw_editor(filename, len);
    for (;;) {
        u8 c = kbd_wait();
        if (c == KEY_ESC) {
            vga_clear();
            vga_line("Edit discarded.", GOLD);
            return;
        }
        if (c == KEY_CTRL_S) {
            edit_buf[len] = 0;
            vga_clear();
            if (fs_write(filename, edit_buf, 0) == 0) {
                vga_print("Saved ", GREEN);
                vga_num((u32)len, CYAN);
                vga_print(" bytes to RAM file: ", GREEN);
                vga_line(filename, WHITE);
            }
            return;
        }
        if (c == KEY_BS) {
            if (len > 0) {
                len--;
                edit_buf[len] = 0;
                redraw_editor(filename, len);
            }
        } else if (c == KEY_ENTER) {
            if (len < RAMFS_DATA_MAX) {
                edit_buf[len++] = '\n';
                edit_buf[len] = 0;
                redraw_editor(filename, len);
            }
        } else if (c >= 32 && c < 127) {
            if (len < RAMFS_DATA_MAX) {
                edit_buf[len++] = (char)c;
                edit_buf[len] = 0;
                redraw_editor(filename, len);
            }
        }
    }
}
