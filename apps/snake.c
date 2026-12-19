/* 贪吃蛇内置应用 (Snake)
 * 支持开始界面、难度选择 (Easy/Normal/Hard)、最高分记录、暂停继续、结算重开与返回 Shell。
 */
#include "apps.h"
#include "vga.h"
#include "keyboard.h"
#include "idt.h"
#include "io.h"

#define BOARD_W 36
#define BOARD_H 17
#define BOARD_N (BOARD_W * BOARD_H)

static int snake_body[BOARD_N];
static int high_score = 0;

/* 四边相连。横向穿越保留原行，纵向穿越保留原列。 */
static int next_head(int pos, int dir) {
    int x = pos % BOARD_W;
    int y = pos / BOARD_W;
    if (dir == 1 || dir == -1) {
        x = (x + dir + BOARD_W) % BOARD_W;
    } else {
        y = (y + dir / BOARD_W + BOARD_H) % BOARD_H;
    }
    return y * BOARD_W + x;
}

static int snake_contains(int pos, int len) {
    for (int i = 0; i < len; i++) {
        if (snake_body[i] == pos) return 1;
    }
    return 0;
}

static void snake_tile(int pos, u8 attr) {
    vga_paint(4 + (pos % BOARD_W) * 2, 4 + pos / BOARD_W, 2, attr);
}

static int spawn_food(int len) {
    int p = (int)(ticks % (u32)BOARD_N);
    while (snake_contains(p, len)) {
        p = (p + 1) % BOARD_N;
    }
    snake_tile(p, 0x60);
    return p;
}

static int choose_difficulty(u32 *delay_ticks, const char **diff_name) {
    vga_clear();
    vga_box(16, 4, 48, 15, vga_text_attr(CYAN));
    vga_label(28, 6, "NEBULA  /  SNAKE", vga_text_attr(GREEN));
    vga_label(23, 8, "High Score (RAM):", vga_text_attr(TEXT));
    vga_number(42, 8, (u32)high_score, vga_text_attr(GOLD));
    vga_label(23, 9, "Wrap: left/right and top/bottom", vga_text_attr(CYAN));

    vga_label(23, 10, "Select Difficulty:", vga_text_attr(WHITE));
    vga_label(25, 11, "1  Easy     (Slow)", vga_text_attr(GREEN));
    vga_label(25, 12, "2  Normal   (Standard)", vga_text_attr(CYAN));
    vga_label(25, 13, "3  Hard     (Fast)", vga_text_attr(RED));
    vga_label(23, 15, "Controls: Arrows / WASD, Space=Pause", vga_text_attr(DIM));
    vga_label(23, 16, "Press 1/2/3/Enter to start, Q/Esc exit", vga_text_attr(GOLD));
    vga_bar("SNAKE MENU    /    1 Easy   2 Normal   3 Hard   Enter Start   Q/Esc Exit");

    for (;;) {
        u8 c = kbd_wait();
        if (c == 'q' || c == 'Q' || c == KEY_ESC) return 0;
        if (c == '1') { *delay_ticks = 22; *diff_name = "EASY";   return 1; }
        if (c == '2' || c == KEY_ENTER) { *delay_ticks = 14; *diff_name = "NORMAL"; return 1; }
        if (c == '3') { *delay_ticks = 8;  *diff_name = "HARD";   return 1; }
    }
}

void app_snake(void) {
    u32 delay_ticks = 14;
    const char *diff_name = "NORMAL";

    for (;;) {
        if (!choose_difficulty(&delay_ticks, &diff_name)) {
            vga_clear();
            return;
        }

play_round:
        vga_clear();
        vga_label(4, 2, "NEBULA / SNAKE", vga_text_attr(GREEN));
        vga_label(22, 2, diff_name, vga_text_attr(CYAN));
        vga_label(34, 2, "WRAP", vga_text_attr(CYAN));
        vga_label(50, 2, "BEST", vga_text_attr(TEXT));
        vga_number(55, 2, (u32)high_score, vga_text_attr(CYAN));
        vga_label(63, 2, "SCORE", vga_text_attr(TEXT));
        vga_number(69, 2, 0, vga_text_attr(GOLD));
        vga_bar("SNAKE    /    WASD or Arrows move    SPACE pause    Q or Esc exit");

        for (int i = 0; i < BOARD_N; i++) snake_tile(i, 0x10);

        int n = 4, dir = 1, turn = 1, paused = 0, exit_now = 0;
        for (int i = 0; i < n; i++) {
            snake_body[i] = 8 * BOARD_W + 12 - i;
            snake_tile(snake_body[i], i ? 0x20 : 0x30);
        }
        int target = spawn_food(n);
        u32 last = ticks;

        for (;;) {
            cpu_halt();
            u8 c = kbd_poll();
            if (c == 'q' || c == 'Q' || c == KEY_ESC) {
                exit_now = 1;
                break;
            }
            if (c == ' ') {
                paused = !paused;
                vga_label(34, 2, paused ? "PAUSED" : "WRAP  ", vga_text_attr(paused ? GOLD : CYAN));
                last = ticks;
            }
            if (paused) continue;

            int k = 0;
            if (c == 'w' || c == 'W' || c == KEY_UP)         k = -BOARD_W;
            else if (c == 's' || c == 'S' || c == KEY_DOWN)  k = BOARD_W;
            else if (c == 'a' || c == 'A' || c == KEY_LEFT)  k = -1;
            else if (c == 'd' || c == 'D' || c == KEY_RIGHT) k = 1;
            if (k && k != -dir) turn = k;

            if (ticks - last < delay_ticks) continue;
            last = ticks;
            dir = turn;

            int p = next_head(snake_body[0], dir);
            int grow = (p == target);
            /* 在回绕后的格子判断自撞。非增长时，旧尾格本步会腾空。 */
            if (snake_contains(p, n - 1 + grow)) {
                break;
            }

            if (!grow) snake_tile(snake_body[n - 1], 0x10);
            else n++;

            snake_tile(snake_body[0], 0x20);
            for (int i = n - 1; i > 0; i--) snake_body[i] = snake_body[i - 1];
            snake_body[0] = p;
            snake_tile(p, 0x30);

            if (grow) {
                int score = n - 4;
                vga_number(69, 2, (u32)score, vga_text_attr(GOLD));
                if (score > high_score) {
                    high_score = score;
                    vga_number(55, 2, (u32)high_score, vga_text_attr(CYAN));
                }
                if (n == BOARD_N) break;
                target = spawn_food(n);
            }
        }

        if (exit_now) {
            vga_clear();
            return;
        }

        int final_score = n - 4;
        vga_paint(18, 10, 44, 0x4F);
        vga_paint(18, 11, 44, 0x4F);
        vga_paint(18, 12, 44, 0x4F);
        vga_label(26, 10, n == BOARD_N ? "YOU WON!" : "GAME OVER!", 0x4E);
        vga_label(39, 10, "Score:", 0x4F);
        vga_number(46, 10, (u32)final_score, 0x4E);
        vga_label(22, 12, "R/Enter: Play Again   M: Menu   Q: Exit", 0x4F);
        vga_bar("GAME OVER    /    R or Enter restart    M menu    Q or Esc exit");

        for (;;) {
            u8 c = kbd_wait();
            if (c == 'r' || c == 'R' || c == KEY_ENTER) goto play_round;
            if (c == 'm' || c == 'M') break;
            if (c == 'q' || c == 'Q' || c == KEY_ESC) {
                vga_clear();
                return;
            }
        }
    }
}
