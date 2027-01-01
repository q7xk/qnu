// kernel/include/qnu/gfx.h: framebuffer graphics and compositing primitives.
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
u32 gfx_width(void);
u32 gfx_height(void);
u32 *gfx_get_back(void);

void gfx_put_pixel(u32 x, u32 y, u32 color);
void gfx_blend_pixel(i32 x, i32 y, u32 argb);
void gfx_fill_rect(u32 x, u32 y, u32 w, u32 h, u32 color);
void gfx_fill_rect_alpha(i32 x, i32 y, i32 w, i32 h, u32 argb);
void gfx_draw_rect(u32 x, u32 y, u32 w, u32 h, u32 color);
void gfx_draw_line(int x0, int y0, int x1, int y1, u32 color);

void gfx_fill_rounded_rect(i32 x, i32 y, i32 w, i32 h, i32 r, u32 argb);
void gfx_stroke_rounded_rect(i32 x, i32 y, i32 w, i32 h, i32 r, u32 argb);
void gfx_fill_circle(i32 cx, i32 cy, i32 r, u32 argb);
void gfx_fill_gradient_v(i32 x, i32 y, i32 w, i32 h, u32 top_rgb, u32 bot_rgb);
void gfx_fill_rounded_gradient_v(i32 x, i32 y, i32 w, i32 h, i32 r, u32 top_argb, u32 bot_argb);
void gfx_draw_shadow(i32 x, i32 y, i32 w, i32 h, i32 r, i32 spread, u8 max_alpha);

void gfx_save_wallpaper(void);
bool gfx_restore_wallpaper(void);
void gfx_clear_wallpaper(void);

void gfx_swap(void);
void gfx_swap_rect(i32 x, i32 y, i32 w, i32 h);

#endif
