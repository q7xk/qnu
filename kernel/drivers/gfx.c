// kernel/drivers/gfx.c: defines gfx_init, gfx_get_fb, gfx_put_pixel.
#include <qnu/gfx.h>
#include <qnu/boot.h>
#include <qnu/mm.h>
#include <qnu/log.h>

static gfx_fb_t fb;

void gfx_init(void) {
    const struct qnu_boot_info *bi = boot_info_get();
    if (!bi || !bi->fb_addr || bi->fb_width == 0 || bi->fb_height == 0) {
        log_write("[GFX] no framebuffer available\n");
        return;
    }
    fb.width = bi->fb_width;
    fb.height = bi->fb_height;
    fb.pitch = bi->fb_pitch;
    fb.bpp = bi->fb_bpp;
    fb.front = (u32 *)bi->fb_addr;
    u64 bytes = (u64)fb.pitch * fb.height;
    fb.back = (u32 *)kmalloc(bytes);
    if (fb.back) {
        for (u64 i = 0; i < bytes / 4; i++) fb.back[i] = 0;
    }
    log_printf("[OK] GFX initialized %ux%u bpp=%u\n", fb.width, fb.height, fb.bpp);
}

gfx_fb_t *gfx_get_fb(void) {
    return &fb;
}

void gfx_put_pixel(u32 x, u32 y, u32 color) {
    if (x >= fb.width || y >= fb.height) return;
    u32 *target = fb.back ? fb.back : fb.front;
    if (!target) return;
    target[y * (fb.pitch / 4) + x] = color;
}

void gfx_fill_rect(u32 x, u32 y, u32 w, u32 h, u32 color) {
    for (u32 dy = 0; dy < h; dy++) {
        for (u32 dx = 0; dx < w; dx++) {
            gfx_put_pixel(x + dx, y + dy, color);
        }
    }
}

void gfx_draw_rect(u32 x, u32 y, u32 w, u32 h, u32 color) {
    if (w == 0 || h == 0) return;
    for (u32 dx = 0; dx < w; dx++) {
        gfx_put_pixel(x + dx, y, color);
        gfx_put_pixel(x + dx, y + h - 1, color);
    }
    for (u32 dy = 0; dy < h; dy++) {
        gfx_put_pixel(x, y + dy, color);
        gfx_put_pixel(x + w - 1, y + dy, color);
    }
}

void gfx_draw_line(int x0, int y0, int x1, int y1, u32 color) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (x0 >= 0 && y0 >= 0) gfx_put_pixel((u32)x0, (u32)y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_swap(void) {
    if (!fb.front || !fb.back) return;
    u64 words = ((u64)fb.pitch * fb.height) / 4;
    for (u64 i = 0; i < words; i++) {
        fb.front[i] = fb.back[i];
    }
}
