// kernel/drivers/serial.c: defines outb, inb, serial_ready.
#include <qnu/types.h>
#include <qnu/log.h>

#define COM1 0x3F8

static inline void outb(u16 port, u8 val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline u8 inb(u16 port) {
    u8 ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static int serial_ready(void) {
    return inb(COM1 + 5) & 0x20;
}

void serial_init(void) {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x03);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
}

void serial_putc(char c) {
    if (c == '\n') {
        while (!serial_ready()) {}
        outb(COM1, '\r');
    }
    while (!serial_ready()) {}
    outb(COM1, (u8)c);
}

void serial_write(const char *s) {
    for (usize i = 0; s[i]; i++) serial_putc(s[i]);
}
