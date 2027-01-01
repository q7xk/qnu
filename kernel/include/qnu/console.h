// kernel/include/qnu/console.h: framebuffer console and terminal scrollback ring buffer.
#ifndef QNU_CONSOLE_H
#define QNU_CONSOLE_H

#include <qnu/types.h>

#define CONSOLE_BUF_COLS 128
#define CONSOLE_BUF_ROWS 256

void console_init(void *fb_addr, u32 width, u32 height, u32 pitch, u32 bpp);
void console_putc(char c);
void console_write(const char *s);
void console_clear(void);

void console_set_gfx_enabled(bool enabled);
bool console_is_gfx_enabled(void);

u32 console_buf_line_count(void);
const char *console_buf_get_line(u32 idx);
u32 console_buf_get_cursor_col(void);
u32 console_buf_get_version(void);
void console_buf_clear(void);

#endif
