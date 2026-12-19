#ifndef NEBULA_RTC_H
#define NEBULA_RTC_H

#include "types.h"

struct rtc_time {
    u16 year;
    u8  month;
    u8  day;
    u8  hour;
    u8  minute;
    u8  second;
};

void rtc_read(struct rtc_time *t);

#endif
