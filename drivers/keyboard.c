/* PS/2 键盘驱动 (IRQ1, 端口 0x60)
 * 使用扫描码集 1 (Scan Code Set 1)，支持：
 *   - 完整英文大小写与符号键 (Shift / CapsLock)
 *   - Ctrl 组合键 (Ctrl+C, Ctrl+L, Ctrl+S, Ctrl+U)
 *   - 0xE0 扩展扫描码 (上下左右方向键、Home、End、Delete)，
 *     与 ASCII 字符严格区分，保证 Shell 历史与贪吃蛇转向互不冲突。
 */
#include "keyboard.h"
#include "io.h"

#define KBD_BUF_SIZE 128

static volatile u8 ring[KBD_BUF_SIZE];
static volatile u8 head = 0;
static volatile u8 tail = 0;

static volatile u8 shift_down = 0;
static volatile u8 ctrl_down = 0;
static volatile u8 caps_lock = 0;
static volatile u8 e0_prefix = 0;

static const char map_normal[128] = {
    [1]  = KEY_ESC,
    [2]  = '1', [3]  = '2', [4]  = '3', [5]  = '4', [6]  = '5',
    [7]  = '6', [8]  = '7', [9]  = '8', [10] = '9', [11] = '0',
    [12] = '-', [13] = '=', [14] = KEY_BS, [15] = KEY_TAB,
    [16] = 'q', [17] = 'w', [18] = 'e', [19] = 'r', [20] = 't',
    [21] = 'y', [22] = 'u', [23] = 'i', [24] = 'o', [25] = 'p',
    [26] = '[', [27] = ']', [28] = KEY_ENTER,
    [30] = 'a', [31] = 's', [32] = 'd', [33] = 'f', [34] = 'g',
    [35] = 'h', [36] = 'j', [37] = 'k', [38] = 'l', [39] = ';',
    [40] = '\'', [41] = '`', [43] = '\\',
    [44] = 'z', [45] = 'x', [46] = 'c', [47] = 'v', [48] = 'b',
    [49] = 'n', [50] = 'm', [51] = ',', [52] = '.', [53] = '/',
    [55] = '*', [57] = ' ',
    /* 小键盘数字与运算符 */
    [71] = '7', [72] = '8', [73] = '9', [74] = '-',
    [75] = '4', [76] = '5', [77] = '6', [78] = '+',
    [79] = '1', [80] = '2', [81] = '3', [82] = '0', [83] = '.'
};

static const char map_shift[128] = {
    [1]  = KEY_ESC,
    [2]  = '!', [3]  = '@', [4]  = '#', [5]  = '$', [6]  = '%',
    [7]  = '^', [8]  = '&', [9]  = '*', [10] = '(', [11] = ')',
    [12] = '_', [13] = '+', [14] = KEY_BS, [15] = KEY_TAB,
    [16] = 'Q', [17] = 'W', [18] = 'E', [19] = 'R', [20] = 'T',
    [21] = 'Y', [22] = 'U', [23] = 'I', [24] = 'O', [25] = 'P',
    [26] = '{', [27] = '}', [28] = KEY_ENTER,
    [30] = 'A', [31] = 'S', [32] = 'D', [33] = 'F', [34] = 'G',
    [35] = 'H', [36] = 'J', [37] = 'K', [38] = 'L', [39] = ':',
    [40] = '"', [41] = '~', [43] = '|',
    [44] = 'Z', [45] = 'X', [46] = 'C', [47] = 'V', [48] = 'B',
    [49] = 'N', [50] = 'M', [51] = '<', [52] = '>', [53] = '?',
    [55] = '*', [57] = ' '
};

static void push_key(u8 code) {
    u8 next = (u8)((head + 1) & (KBD_BUF_SIZE - 1));
    if (next != tail) {
        ring[head] = code;
        head = next;
    }
}

void keyboard_isr(void) {
    u8 sc = inb(0x60);

    if (sc == 0xE0) {
        e0_prefix = 1;
        outb(0x20, 0x20);
        return;
    }

    if (e0_prefix) {
        e0_prefix = 0;
        if (!(sc & 0x80)) {
            switch (sc) {
                case 0x48: push_key(KEY_UP);    break;
                case 0x50: push_key(KEY_DOWN);  break;
                case 0x4B: push_key(KEY_LEFT);  break;
                case 0x4D: push_key(KEY_RIGHT); break;
                case 0x47: push_key(KEY_HOME);  break;
                case 0x4F: push_key(KEY_END);   break;
                case 0x53: push_key(KEY_DEL);   break;
                case 0x1C: push_key(KEY_ENTER); break;
                case 0x35: push_key('/');       break;
                default: break;
            }
        }
        outb(0x20, 0x20);
        return;
    }

    /* 修饰键状态跟踪 */
    if (sc == 0x2A || sc == 0x36) { shift_down = 1; outb(0x20, 0x20); return; }
    if (sc == 0xAA || sc == 0xB6) { shift_down = 0; outb(0x20, 0x20); return; }
    if (sc == 0x1D) { ctrl_down = 1; outb(0x20, 0x20); return; }
    if (sc == 0x9D) { ctrl_down = 0; outb(0x20, 0x20); return; }
    if (sc == 0x3A) { caps_lock ^= 1; outb(0x20, 0x20); return; }

    /* 仅处理按下事件 (bit 7 为 0) */
    if (sc < 128) {
        char ch = shift_down ? map_shift[sc] : map_normal[sc];
        if (ch) {
            if (caps_lock && ch >= 'a' && ch <= 'z') {
                ch = (char)(ch - 'a' + 'A');
            } else if (caps_lock && shift_down && ch >= 'A' && ch <= 'Z') {
                ch = (char)(ch - 'A' + 'a');
            }
            if (ctrl_down) {
                if (ch == 'c' || ch == 'C') ch = KEY_CTRL_C;
                else if (ch == 'l' || ch == 'L') ch = KEY_CTRL_L;
                else if (ch == 's' || ch == 'S') ch = KEY_CTRL_S;
                else if (ch == 'u' || ch == 'U') ch = KEY_CTRL_U;
            }
            push_key((u8)ch);
        }
    }

    outb(0x20, 0x20);
}

u8 kbd_poll(void) {
    if (head == tail) return 0;
    u8 c = ring[tail];
    tail = (u8)((tail + 1) & (KBD_BUF_SIZE - 1));
    return c;
}

u8 kbd_wait(void) {
    u8 c;
    while (!(c = kbd_poll())) {
        cpu_halt();
    }
    return c;
}

void kbd_flush(void) {
    u32 f = irq_save();
    head = tail = 0;
    irq_restore(f);
}
