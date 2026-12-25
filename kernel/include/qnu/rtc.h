// kernel/include/qnu/rtc.h: defines rtc_init, rtc_read_time, rtc_unix_epoch.
#ifndef QNU_RTC_H
#define QNU_RTC_H

#include <qnu/types.h>

typedef struct {
    u16 year;
    u8 month;
    u8 day;
    u8 hour;
    u8 minute;
    u8 second;
} rtc_time_t;

void rtc_init(void);
void rtc_read_time(rtc_time_t *out);
i64 rtc_unix_epoch(void);

#endif
