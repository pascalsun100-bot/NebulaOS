#ifndef NEBULA_KEYBOARD_H
#define NEBULA_KEYBOARD_H

#include "types.h"

/* 特殊功能键码 (>= 0x80，与 ASCII 字符严格区分) */
#define KEY_ESC    27
#define KEY_BS     8
#define KEY_TAB    '\t'
#define KEY_ENTER  '\n'

#define KEY_CTRL_C 3
#define KEY_CTRL_L 12
#define KEY_CTRL_S 19
#define KEY_CTRL_U 21

#define KEY_UP     0x80
#define KEY_DOWN   0x81
#define KEY_LEFT   0x82
#define KEY_RIGHT  0x83
#define KEY_HOME   0x84
#define KEY_END    0x85
#define KEY_DEL    0x86

void keyboard_isr(void);
u8   kbd_poll(void);
u8   kbd_wait(void);
void kbd_flush(void);

#endif
