// kernel/include/qnu/tty.h: defines tty_init, tty_get, tty_read.
#ifndef QNU_TTY_H
#define QNU_TTY_H

#include <qnu/types.h>

#define TTY_ICANON 0x01
#define TTY_ECHO   0x02
#define TTY_ISIG   0x04

#define TTY_BUF_SIZE 1024

typedef struct {
    u32 flags;
    int fg_pgid;
    int sid;
    char in_buf[TTY_BUF_SIZE];
    u32 in_head;
    u32 in_tail;
    char line_buf[256];
    u32 line_len;
} tty_t;

void tty_init(void);
tty_t *tty_get(void);
int tty_read(char *buf, u32 len);
int tty_write(const char *buf, u32 len);
void tty_input_char(char c);
int tty_set_pgid(int pgid);
int tty_get_pgid(void);

#endif
