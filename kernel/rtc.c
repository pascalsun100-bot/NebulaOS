/* CMOS RTC 实时时钟驱动 (端口 0x70 索引 / 0x71 数据)
 * 读取真实主板 CMOS RTC 寄存器，自动处理 UIP 更新标志、BCD/二进制编码及 12/24 小时制。
 */
#include "rtc.h"
#include "io.h"

static u8 cmos_read(u8 reg) {
    outb(0x70, (u8)(reg & 0x7F));
    return inb(0x71);
}

static int rtc_updating(void) {
    outb(0x70, 0x0A);
    return (inb(0x71) & 0x80) != 0;
}

static u8 bcd2bin(u8 bcd) {
    return (u8)((bcd & 0x0F) + ((bcd >> 4) * 10));
}

/* 12 AM 为零点，12 PM 为正午。先摘掉 PM 标记，再处理 BCD。 */
static u8 rtc_hour24(u8 value, u8 reg_b) {
    u8 hour = value & 0x7Fu;
    if (!(reg_b & 0x04)) hour = bcd2bin(hour);
    if (reg_b & 0x02) return hour;
    return (u8)(hour % 12u + ((value & 0x80) ? 12u : 0u));
}

void rtc_read(struct rtc_time *t) {
    u8 sec, min, hour, day, mon, yr, cen, reg_b;
    u8 sec2, min2, hour2, day2, mon2, yr2;

    /* 连续两次读取一致，防止跨秒跳变读到撕裂数据 */
    do {
        while (rtc_updating()) {}
        sec  = cmos_read(0x00);
        min  = cmos_read(0x02);
        hour = cmos_read(0x04);
        day  = cmos_read(0x07);
        mon  = cmos_read(0x08);
        yr   = cmos_read(0x09);
        cen  = cmos_read(0x32);

        while (rtc_updating()) {}
        sec2  = cmos_read(0x00);
        min2  = cmos_read(0x02);
        hour2 = cmos_read(0x04);
        day2  = cmos_read(0x07);
        mon2  = cmos_read(0x08);
        yr2   = cmos_read(0x09);
    } while (sec != sec2 || min != min2 || hour != hour2 ||
             day != day2 || mon != mon2 || yr != yr2);

    reg_b = cmos_read(0x0B);

    if (!(reg_b & 0x04)) {
        sec  = bcd2bin(sec);
        min  = bcd2bin(min);
        day  = bcd2bin(day);
        mon  = bcd2bin(mon);
        yr   = bcd2bin(yr);
        if (cen != 0) cen = bcd2bin(cen);
    }

    hour = rtc_hour24(hour, reg_b);

    u16 base_cen = (cen >= 19 && cen <= 21) ? (u16)(cen * 100u) : 2000u;
    t->year   = (u16)(base_cen + yr);
    t->month  = mon;
    t->day    = day;
    t->hour   = hour;
    t->minute = min;
    t->second = sec;
}
