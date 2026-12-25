// kernel/include/qnu/serial.h: defines serial_init, serial_putc, serial_write.
#ifndef QNU_SERIAL_H
#define QNU_SERIAL_H
void serial_init(void);
void serial_putc(char c);
void serial_write(const char *s);
#endif
