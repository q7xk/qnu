// kernel/include/qnu/dmesg.h: defines dmesg_init, dmesg_putc, dmesg_write.
#ifndef QNU_DMESG_H
#define QNU_DMESG_H

#include <qnu/types.h>

void dmesg_init(void);
void dmesg_putc(char c);
void dmesg_write(const char *s, usize len);
usize dmesg_read(char *out, usize max_len);
usize dmesg_len(void);

#endif
