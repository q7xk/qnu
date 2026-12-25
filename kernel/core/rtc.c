// kernel/core/rtc.c: real-time clock access (cmos_read, cmos_updating, bcd_to_bin).
#include <qnu/rtc.h>
#include <qnu/io.h>
#include <qnu/log.h>

#define CMOS_ADDR 0x70
#define CMOS_DATA 0x71

static rtc_time_t boot_rtc_time;
static i64 boot_epoch = 1766000000;

static u8 cmos_read(u8 reg) {
    outb(CMOS_ADDR, reg);
    return inb(CMOS_DATA);
}

static bool cmos_updating(void) {
    outb(CMOS_ADDR, 0x0A);
    return (inb(CMOS_DATA) & 0x80) != 0;
}

static u8 bcd_to_bin(u8 bcd) {
    return (u8)(((bcd >> 4) * 10) + (bcd & 0x0F));
}

void rtc_read_time(rtc_time_t *out) {
    if (!out) return;
    while (cmos_updating()) {}

    u8 sec  = cmos_read(0x00);
    u8 min  = cmos_read(0x02);
    u8 hour = cmos_read(0x04);
    u8 day  = cmos_read(0x07);
    u8 mon  = cmos_read(0x08);
    u8 year = cmos_read(0x09);
    u8 regb = cmos_read(0x0B);

    if ((regb & 0x04) == 0) {
        sec  = bcd_to_bin(sec);
        min  = bcd_to_bin(min);
        hour = bcd_to_bin((u8)(hour & 0x7F)) | (u8)(hour & 0x80);
        day  = bcd_to_bin(day);
        mon  = bcd_to_bin(mon);
        year = bcd_to_bin(year);
    }

    if ((regb & 0x02) == 0 && (hour & 0x80)) {
        hour = (u8)(((hour & 0x7F) + 12) % 24);
    }

    out->year   = (u16)(2000 + year);
    out->month  = mon;
    out->day    = day;
    out->hour   = hour;
    out->minute = min;
    out->second = sec;
}

static bool is_leap(u16 y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

i64 rtc_unix_epoch(void) {
    rtc_time_t t;
    rtc_read_time(&t);
    if (t.year < 1970 || t.month < 1 || t.month > 12 || t.day < 1 || t.day > 31) {
        return boot_epoch;
    }

    static const u16 mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    i64 days = 0;
    for (u16 y = 1970; y < t.year; y++) {
        days += is_leap(y) ? 366 : 365;
    }
    for (u8 m = 1; m < t.month; m++) {
        days += mdays[m - 1];
        if (m == 2 && is_leap(t.year)) days += 1;
    }
    days += (i64)(t.day - 1);
    return days * 86400 + (i64)t.hour * 3600 + (i64)t.minute * 60 + (i64)t.second;
}

void rtc_init(void) {
    rtc_read_time(&boot_rtc_time);
    boot_epoch = rtc_unix_epoch();
    log_printf("[RTC] %u-%u-%u %u:%u:%u UTC\n",
               boot_rtc_time.year, boot_rtc_time.month, boot_rtc_time.day,
               boot_rtc_time.hour, boot_rtc_time.minute, boot_rtc_time.second);
}
