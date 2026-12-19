/* 只运行小时换算函数。测试替身不会访问硬件端口。 */
#include "types.h"
#define NEBULA_IO_H
static u8 inb(u16 port) { (void)port; return 0; }
static void outb(u16 port,u8 value) { (void)port; (void)value; }
#include "../kernel/rtc.c"
int main(void) {
    for (int h=0;h<24;h++) {
        for (int mode=0;mode<8;mode+=2) {
            int v = (mode&2) ? h : (h%12 ? h%12 : 12);
            if (!(mode&4)) v=(v/10)*16+v%10;
            if (!(mode&2) && h>=12) v |= 0x80;
            if (rtc_hour24(v,mode)!=h) return 1;
        }
    }
    return 0;
}
