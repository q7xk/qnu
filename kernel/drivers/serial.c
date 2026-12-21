#include <qnu/types.h>
#include <qnu/log.h>
#include <qnu/tty.h>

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
    outb(COM1 + 1, 0x01); /* enable received-data interrupt (IRQ4) */
}

/* IRQ4 handler: drain RX FIFO into the TTY layer. Runs in interrupt
 * context — tty_input_char only echoes/enqueues. */
void serial_rx_irq(void) {
    while (inb(COM1 + 5) & 0x01) {
        char c = (char)inb(COM1 + 0);
        tty_input_char(c);
    }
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
