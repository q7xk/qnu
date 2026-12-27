// kernel/rust/src/serial.rs: COM1 serial port driver (serial_init, serial_putc, serial_write).
use crate::abi::{inb, outb};

const COM1: u16 = 0x3F8;

#[inline(always)]
unsafe fn serial_ready() -> bool {
    (inb(COM1 + 5) & 0x20) != 0
}

#[no_mangle]
pub unsafe extern "C" fn serial_init() {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x03);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
}

#[no_mangle]
pub unsafe extern "C" fn serial_putc(c: u8) {
    if c == b'\n' {
        while !serial_ready() {}
        outb(COM1, b'\r');
    }
    while !serial_ready() {}
    outb(COM1, c);
}

#[no_mangle]
pub unsafe extern "C" fn serial_write(s: *const u8) {
    let mut i: usize = 0;
    while *s.add(i) != 0 {
        serial_putc(*s.add(i));
        i += 1;
    }
}
