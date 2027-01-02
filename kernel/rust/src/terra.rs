// kernel/rust/src/terra.rs: safe Rust date/time and Terra desktop text formatters.
// Exposed to the C GUI via `extern "C"` symbols.

const DAYS: [&str; 7] = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
const DAYS_SHORT: [&str; 7] = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
const MONTHS: [&str; 12] = [
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December",
];
const MONTHS_SHORT: [&str; 12] = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

struct Writer<'a> {
    buf: &'a mut [u8],
    pos: usize,
}

impl<'a> Writer<'a> {
    fn new(buf: &'a mut [u8]) -> Self { Self { buf, pos: 0 } }
    fn byte(&mut self, b: u8) {
        if self.pos + 1 < self.buf.len() {
            self.buf[self.pos] = b;
            self.pos += 1;
        }
    }
    fn push(&mut self, s: &str) {
        for &b in s.as_bytes() { self.byte(b); }
    }
    fn num2(&mut self, v: u8) {
        self.byte(b'0' + ((v / 10) % 10));
        self.byte(b'0' + (v % 10));
    }
    fn finish(self) {
        if self.pos < self.buf.len() { self.buf[self.pos] = 0; }
        else if !self.buf.is_empty() { self.buf[self.buf.len() - 1] = 0; }
    }
}

/// Tomohiko Sakamoto's weekday algorithm: 0 = Sunday .. 6 = Saturday.
#[no_mangle]
pub extern "C" fn terra_weekday(year: u16, month: u8, day: u8) -> u32 {
    static T: [u8; 12] = [0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4];
    let y = year as i32 - if month < 3 { 1 } else { 0 };
    let m = (month as i32).clamp(1, 12) - 1;
    let d = day as i32;
    let w = (y + y / 4 - y / 100 + y / 400 + T[m as usize] as i32 + d) % 7;
    w.rem_euclid(7) as u32
}

/// "SATURDAY / JANUARY 01" with the spaced lettering used by the Terra clock widget.
#[no_mangle]
pub unsafe extern "C" fn terra_date_spaced(out: *mut u8, cap: usize, year: u16, month: u8, day: u8) {
    if out.is_null() || cap == 0 { return; }
    let mut w = Writer::new(core::slice::from_raw_parts_mut(out, cap));
    let wd = DAYS[terra_weekday(year, month, day) as usize];
    let mo = MONTHS[(month as usize).clamp(1, 12) - 1];
    for b in wd.bytes() {
        w.byte(b.to_ascii_uppercase());
        w.byte(b' ');
    }
    w.byte(b' '); w.byte(b'/'); w.byte(b' '); w.byte(b' ');
    for b in mo.bytes() {
        w.byte(b.to_ascii_uppercase());
        w.byte(b' ');
    }
    w.byte(b' ');
    w.num2(day.clamp(1, 31));
    w.finish();
}

/// "Sat, Jan 1" used in the centered top bar.
#[no_mangle]
pub unsafe extern "C" fn terra_date_short(out: *mut u8, cap: usize, year: u16, month: u8, day: u8) {
    if out.is_null() || cap == 0 { return; }
    let mut w = Writer::new(core::slice::from_raw_parts_mut(out, cap));
    let wd = DAYS_SHORT[terra_weekday(year, month, day) as usize];
    let mo = MONTHS_SHORT[(month as usize).clamp(1, 12) - 1];
    w.push(wd); w.push(", "); w.push(mo); w.byte(b' ');
    w.num2(day.clamp(1, 31));
    // Trim leading zero for single-digit days to match "Sat, Jan 1".
    if w.pos >= 2 && *out.add(w.pos - 2) == b'0' {
        // Shift the last character one position left.
        let last = *out.add(w.pos - 1);
        *out.add(w.pos - 2) = last;
        w.pos -= 1;
    }
    w.finish();
}

/// "14:30" from 24-hour RTC values.
#[no_mangle]
pub unsafe extern "C" fn terra_clock(out: *mut u8, cap: usize, hour: u8, minute: u8) {
    if out.is_null() || cap == 0 { return; }
    let mut w = Writer::new(core::slice::from_raw_parts_mut(out, cap));
    w.num2(hour % 24);
    w.byte(b':');
    w.num2(minute % 60);
    w.finish();
}
