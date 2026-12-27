// kernel/rust/src/rtc.rs: real-time clock access (cmos_read, cmos_updating, bcd_to_bin).
const CMOS_ADDR: u16 = 0x70;
const CMOS_DATA: u16 = 0x71;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct RtcTime {
    pub year: u16,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
}

static mut BOOT_RTC_TIME: RtcTime = RtcTime {
    year: 0,
    month: 0,
    day: 0,
    hour: 0,
    minute: 0,
    second: 0,
};
static mut BOOT_EPOCH: i64 = 1766000000;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
}

use crate::abi::{inb, outb};

unsafe fn cmos_read(reg: u8) -> u8 {
    outb(CMOS_ADDR, reg);
    inb(CMOS_DATA)
}

unsafe fn cmos_updating() -> bool {
    outb(CMOS_ADDR, 0x0A);
    (inb(CMOS_DATA) & 0x80) != 0
}

unsafe fn bcd_to_bin(bcd: u8) -> u8 {
    (((bcd >> 4) * 10) + (bcd & 0x0F)) as u8
}

#[no_mangle]
pub unsafe extern "C" fn rtc_read_time(out: *mut RtcTime) {
    if out.is_null() {
        return;
    }
    while cmos_updating() {}

    let mut sec = cmos_read(0x00);
    let mut min = cmos_read(0x02);
    let mut hour = cmos_read(0x04);
    let mut day = cmos_read(0x07);
    let mut mon = cmos_read(0x08);
    let mut year = cmos_read(0x09);
    let regb = cmos_read(0x0B);

    if (regb & 0x04) == 0 {
        sec = bcd_to_bin(sec);
        min = bcd_to_bin(min);
        hour = bcd_to_bin(hour & 0x7F) | (hour & 0x80);
        day = bcd_to_bin(day);
        mon = bcd_to_bin(mon);
        year = bcd_to_bin(year);
    }

    if (regb & 0x02) == 0 && (hour & 0x80) != 0 {
        hour = (((hour & 0x7F) + 12) % 24) as u8;
    }

    (*out).year = 2000 + year as u16;
    (*out).month = mon;
    (*out).day = day;
    (*out).hour = hour;
    (*out).minute = min;
    (*out).second = sec;
}

unsafe fn is_leap(y: u16) -> bool {
    (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0)
}

#[no_mangle]
pub unsafe extern "C" fn rtc_unix_epoch() -> i64 {
    let mut t: RtcTime = core::mem::zeroed();
    rtc_read_time(&mut t);
    if t.year < 1970 || t.month < 1 || t.month > 12 || t.day < 1 || t.day > 31 {
        return BOOT_EPOCH;
    }

    const MDAYS: [u16; 12] = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
    let mut days: i64 = 0;
    let mut y: u16 = 1970;
    while y < t.year {
        days += if is_leap(y) { 366 } else { 365 };
        y += 1;
    }
    let mut m: u8 = 1;
    while m < t.month {
        days += MDAYS[(m - 1) as usize] as i64;
        if m == 2 && is_leap(t.year) {
            days += 1;
        }
        m += 1;
    }
    days += (t.day - 1) as i64;
    days * 86400 + t.hour as i64 * 3600 + t.minute as i64 * 60 + t.second as i64
}

#[no_mangle]
pub unsafe extern "C" fn rtc_init() {
    rtc_read_time(&mut BOOT_RTC_TIME);
    BOOT_EPOCH = rtc_unix_epoch();
    log_printf(
        b"[RTC] %u-%u-%u %u:%u:%u UTC\n\0".as_ptr(),
        BOOT_RTC_TIME.year as u32,
        BOOT_RTC_TIME.month as u32,
        BOOT_RTC_TIME.day as u32,
        BOOT_RTC_TIME.hour as u32,
        BOOT_RTC_TIME.minute as u32,
        BOOT_RTC_TIME.second as u32,
    );
}
