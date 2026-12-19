/* 数字猜谜小游戏 (1..100)，使用 PIT ticks 与 RTC 秒数生成伪随机目标 */
#include "apps.h"
#include "vga.h"
#include "keyboard.h"
#include "idt.h"
#include "rtc.h"

void app_guess(void) {
    vga_clear();
    vga_bar("GUESS GAME    /    Type number 1-100 and Enter    Q or Esc exit");
    vga_line("NEBULA / NUMBER GUESSING GAME (1 - 100)", CYAN);
    vga_line("Guess the secret number within 7 attempts.", TEXT);

    for (;;) {
        struct rtc_time rt;
        rtc_read(&rt);
        u32 seed = ticks ^ ((u32)rt.second * 131u) ^ ((u32)rt.minute * 17u);
        u32 secret = (seed % 100u) + 1u;
        int attempts = 0;
        int won = 0;

        vga_newline();
        vga_line("New round started! Enter your guess (or 'q' to quit):", GOLD);

        while (attempts < 7) {
            vga_print("Attempt ", TEXT);
            vga_num((u32)(attempts + 1), CYAN);
            vga_print("/7 > ", TEXT);

            char buf[16];
            int n = 0;
            int quit = 0;
            for (;;) {
                vga_draw_cursor(1);
                u8 c = kbd_wait();
                vga_draw_cursor(0);
                if (c == KEY_ESC || c == KEY_CTRL_C) { quit = 1; break; }
                if (c == KEY_ENTER) break;
                if (c == KEY_BS) {
                    if (n > 0) { n--; vga_erase_prev(); }
                } else if (n < 12 && c >= 32 && c < 127) {
                    buf[n++] = (char)c;
                    vga_put((char)c, WHITE);
                }
            }
            buf[n] = 0;
            vga_newline();
            if (quit || str_eq(buf, "q") || str_eq(buf, "quit")) {
                vga_clear();
                return;
            }

            u32 g = 0;
            if (!parse_u32(buf, &g) || g < 1u || g > 100u) {
                vga_line("Invalid input. Please enter an integer between 1 and 100.", RED);
                continue;
            }
            attempts++;
            if (g == secret) {
                vga_print("Correct! You guessed ", GREEN);
                vga_num(secret, GOLD);
                vga_print(" in ", GREEN);
                vga_num((u32)attempts, CYAN);
                vga_line(" attempts!", GREEN);
                won = 1;
                break;
            } else if (g < secret) {
                vga_line("Too LOW!", CYAN);
            } else {
                vga_line("Too HIGH!", GOLD);
            }
        }

        if (!won) {
            vga_print("Out of attempts! The secret number was ", RED);
            vga_num(secret, GOLD);
            vga_line(".", RED);
        }
        vga_print("Play again? (y/n): ", WHITE);
        u8 c = kbd_wait();
        vga_put((char)c, CYAN);
        vga_newline();
        if (c != 'y' && c != 'Y') break;
    }
    vga_clear();
}
