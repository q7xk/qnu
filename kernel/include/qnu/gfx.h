// kernel/include/qnu/gfx.h: defines gfx_init, gfx_get_fb, gfx_put_pixel.
#ifndef QNU_GFX_H
#define QNU_GFX_H

#include <qnu/types.h>

typedef struct {
    u32 width;
    u32 height;
    u32 pitch;
    u32 bpp;
    u32 *front;
    u32 *back;
} gfx_fb_t;

void gfx_init(void);
gfx_fb_t *gfx_get_fb(void);
void gfx_put_pixel(u32 x, u32 y, u32 color);
void gfx_fill_rect(u32 x, u32 y, u32 w, u32 h, u32 color);
void gfx_draw_rect(u32 x, u32 y, u32 w, u32 h, u32 color);
void gfx_draw_line(int x0, int y0, int x1, int y1, u32 color);
void gfx_swap(void);

#endif
