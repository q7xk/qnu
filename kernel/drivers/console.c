// kernel/drivers/console.c: framebuffer console with persistent scrollback buffer for GUI Terminal.
#include <qnu/console.h>

static u32 *fb;
static u32 fb_w, fb_h, fb_pitch_pixels;
static u32 cur_x, cur_y;
static u32 fg = 0xE6EDF3;
static u32 bg = 0x0B0F14;
static bool gfx_enabled = true;
static const u32 CHAR_W = 8;
static const u32 CHAR_H = 16;

/* Scrollback ring buffer for the macOS-style graphical Terminal. */
static char line_buf[CONSOLE_BUF_ROWS][CONSOLE_BUF_COLS + 1];
static u32 line_head = 0;   /* index of oldest line */
static u32 line_count = 1;  /* number of valid lines (1..CONSOLE_BUF_ROWS) */
static u32 line_col = 0;    /* cursor column in current (last) line */
static u32 buf_version = 0; /* incremented on every change for fast redraw */

/* 8x16 bitmap font for ASCII 32-126, 16 bytes per glyph */
static const u8 font[95][16] = {
#include "font8x16.inc"
};

static u32 cur_line_slot(void) {
    return (line_head + line_count - 1) % CONSOLE_BUF_ROWS;
}

static void buf_newline(void) {
    if (line_count < CONSOLE_BUF_ROWS) {
        line_count++;
    } else {
        line_head = (line_head + 1) % CONSOLE_BUF_ROWS;
    }
    u32 slot = cur_line_slot();
    line_buf[slot][0] = 0;
    line_col = 0;
    buf_version++;
}

static void buf_putc(char c) {
    u32 slot = cur_line_slot();
    if (c == '\n') {
        buf_newline();
        return;
    }
    if (c == '\r') {
        line_col = 0;
        buf_version++;
        return;
    }
    if (c == '\b' || c == 127) {
        if (line_col > 0) {
            line_col--;
            line_buf[slot][line_col] = 0;
            buf_version++;
        }
        return;
    }
    if (c == '\t') {
        u32 next = (line_col + 4) & ~3u;
        while (line_col < next && line_col < CONSOLE_BUF_COLS) {
            line_buf[slot][line_col++] = ' ';
        }
        line_buf[slot][line_col] = 0;
        buf_version++;
        return;
    }
    if (c >= 32 && c <= 126) {
        if (line_col >= CONSOLE_BUF_COLS) {
            buf_newline();
            slot = cur_line_slot();
        }
        line_buf[slot][line_col++] = c;
        line_buf[slot][line_col] = 0;
        buf_version++;
    }
}

static void draw_char(char c, u32 x, u32 y) {
    if (c < 32 || c > 126) c = '?';
    const u8 *g = font[(int)c - 32];
    for (u32 row = 0; row < CHAR_H; row++) {
        u8 bits = g[row];
        for (u32 col = 0; col < CHAR_W; col++) {
            u32 color = (bits & (0x80 >> col)) ? fg : bg;
            u32 px = x + col;
            u32 py = y + row;
            if (px < fb_w && py < fb_h) fb[py * fb_pitch_pixels + px] = color;
        }
    }
}

void console_clear(void) {
    if (!fb || !gfx_enabled) return;
    for (u32 y = 0; y < fb_h; y++)
        for (u32 x = 0; x < fb_w; x++)
            fb[y * fb_pitch_pixels + x] = bg;
    cur_x = 0; cur_y = 0;
}

static void scroll(void) {
    if (!fb || !gfx_enabled) return;
    u32 screen_rows = fb_h / CHAR_H;
    if (screen_rows == 0) return;
    for (u32 y = 0; y < (screen_rows - 1) * CHAR_H; y++) {
        for (u32 x = 0; x < fb_w; x++) {
            fb[y * fb_pitch_pixels + x] = fb[(y + CHAR_H) * fb_pitch_pixels + x];
        }
    }
    for (u32 y = (screen_rows - 1) * CHAR_H; y < fb_h; y++) {
        for (u32 x = 0; x < fb_w; x++) {
            fb[y * fb_pitch_pixels + x] = bg;
        }
    }
    if (cur_y >= CHAR_H) cur_y -= CHAR_H;
}

void console_init(void *fb_addr, u32 width, u32 height, u32 pitch, u32 bpp) {
    line_head = 0;
    line_count = 1;
    line_col = 0;
    line_buf[0][0] = 0;
    buf_version++;
    if (bpp != 32) { fb = NULL; return; }
    fb = (u32 *)fb_addr;
    fb_w = width;
    fb_h = height;
    fb_pitch_pixels = pitch / 4;
    cur_x = 0; cur_y = 0;
    if (gfx_enabled) console_clear();
}

void console_putc(char c) {
    buf_putc(c);
    if (!fb || !gfx_enabled) return;
    if (c == '\n') { cur_x = 0; cur_y += CHAR_H; }
    else if (c == '\r') { cur_x = 0; }
    else if (c == '\b' || c == 127) {
        if (cur_x >= CHAR_W) { cur_x -= CHAR_W; draw_char(' ', cur_x, cur_y); }
    } else {
        draw_char(c, cur_x, cur_y);
        cur_x += CHAR_W;
        if (cur_x + CHAR_W > fb_w) { cur_x = 0; cur_y += CHAR_H; }
    }
    if (cur_y + CHAR_H > fb_h) scroll();
}

void console_write(const char *s) {
    while (*s) console_putc(*s++);
}

void console_set_gfx_enabled(bool enabled) {
    gfx_enabled = enabled;
}

bool console_is_gfx_enabled(void) {
    return gfx_enabled;
}

u32 console_buf_line_count(void) {
    return line_count;
}

const char *console_buf_get_line(u32 idx) {
    if (idx >= line_count) return "";
    return line_buf[(line_head + idx) % CONSOLE_BUF_ROWS];
}

u32 console_buf_get_cursor_col(void) {
    return line_col;
}

u32 console_buf_get_version(void) {
    return buf_version;
}

void console_buf_clear(void) {
    line_head = 0;
    line_count = 1;
    line_col = 0;
    line_buf[0][0] = 0;
    buf_version++;
}
