// kernel/gui/plymouth.c: QNU Plymouth boot splash driven by branding/*.svg.
// The logo and 12-frame spinner are generated from SVG by tools/gen_branding.py.
#include <qnu/gui.h>
#include <qnu/gfx.h>
#include <qnu/console.h>
#include "branding_art.h"

static bool ply_active = false;
static u32 ply_frame = 0;
static u32 ply_percent = 5;
static const char *ply_status = "Initializing QNU...";
static i32 ply_spin_cx = 0;
static i32 ply_spin_cy = 0;

static void draw_art(const u32 *argb, i32 size, i32 x, i32 y, i32 scale) {
    if (!argb || scale < 1) return;
    for (i32 py = 0; py < size; py++) {
        for (i32 px = 0; px < size; px++) {
            u32 c = argb[py * size + px];
            u8 a = (u8)(c >> 24);
            if (!a) continue;
            if (scale == 1) {
                gfx_blend_pixel(x + px, y + py, c);
            } else {
                for (i32 sy = 0; sy < scale; sy++)
                    for (i32 sx = 0; sx < scale; sx++)
                        gfx_blend_pixel(x + px * scale + sx, y + py * scale + sy, c);
            }
        }
    }
}

static void ply_background_patch(i32 x0, i32 y0, i32 x1, i32 y1) {
    u32 h = gfx_height();
    for (i32 y = y0; y < y1; y++) {
        u32 c = BRANDING_COLOR_BG;
        if (y > (i32)(h / 2)) c = BRANDING_COLOR_BG2;
        for (i32 x = x0; x < x1; x++) {
            gfx_put_pixel((u32)x, (u32)y, c);
            if ((x - 32) % 48 == 0 && (y - 32) % 48 == 0)
                gfx_blend_pixel(x, y, 0x14A5B4FCu);
        }
    }
}

static void plymouth_draw(u32 percent, const char *status) {
    u32 w = gfx_width();
    u32 h = gfx_height();
    if (w == 0 || h == 0) return;

    ply_percent = percent > 100 ? 100 : percent;
    ply_status = status ? status : "";

    i32 cx = (i32)(w / 2);
    i32 cy = (i32)(h / 2);

    // Clean industrial #101114 -> #15171E background
    gfx_fill_gradient_v(0, 0, (i32)w, (i32)h, BRANDING_COLOR_BG, BRANDING_COLOR_BG2);

    // Subtle precision dot grid (matching branding/boot-splash.svg)
    for (i32 gy = 32; gy < (i32)h; gy += 48)
        for (i32 gx = 32; gx < (i32)w; gx += 48)
            gfx_blend_pixel(gx, gy, 0x14A5B4FCu);

    // Restrained periwinkle radial halo behind the SVG QNU mark
    i32 gr = 130;
    i32 hy = cy - 20;
    for (i32 dy = -gr; dy <= gr; dy++) {
        for (i32 dx = -gr; dx <= gr; dx++) {
            i32 d2 = dx * dx + dy * dy;
            if (d2 >= gr * gr) continue;
            i32 rem = gr * gr - d2;
            u32 f = (u32)(rem * 255 / (gr * gr));
            u32 a = (24u * f * f) / (255u * 255u);
            if (a > 0) gfx_blend_pixel(cx + dx, hy + dy, (a << 24) | 0xA5B4FCu);
        }
    }

    // Spinner from branding/plymouth-spinner.svg (rotating in plymouth_tick)
    ply_spin_cx = cx - BRANDING_SPINNER_SIZE / 2;
    ply_spin_cy = cy - 160;
    draw_art(branding_spinner_frames[ply_frame % BRANDING_SPINNER_FRAMES],
             BRANDING_SPINNER_SIZE, ply_spin_cx, ply_spin_cy, 1);

    // SVG QNU emblem
    draw_art(branding_logo_argb, BRANDING_LOGO_SIZE,
             cx - BRANDING_LOGO_SIZE, cy - 92, 2);

    // Wordmark & tagline
    gui_draw_text_center(cx, cy + 16, "QNU", BRANDING_COLOR_TEXT, 2);
    gui_draw_text_center(cx, cy + 56, "A different foundation. A new computing experience.",
                         BRANDING_COLOR_MUTED, 1);

    // Minimalist segmented progress bar
    i32 bar_w = 280, bar_h = 4;
    i32 bx = cx - bar_w / 2, by = cy + 96;
    gfx_fill_rounded_rect(bx, by, bar_w, bar_h, 2, BRANDING_COLOR_TRACK);
    i32 fill_w = (bar_w * (i32)ply_percent) / 100;
    if (fill_w > 2)
        gfx_fill_rounded_gradient_v(bx, by, fill_w, bar_h, 2,
                                    BRANDING_COLOR_PRIMARY, BRANDING_COLOR_ACCENT);

    if (ply_status[0])
        gui_draw_text_center(cx, by + 18, ply_status, BRANDING_COLOR_MUTED, 1);

    gui_draw_text_center(cx, (i32)h - 32, "QNU 0.2  •  x86_64  •  UEFI / Limine",
                         0x559296A3u, 1);
    gfx_swap();
}

void plymouth_init(void) {
    if (gfx_width() == 0 || gfx_height() == 0) {
        ply_active = false;
        return;
    }
    console_set_gfx_enabled(false);
    ply_active = true;
    ply_frame = 0;
    plymouth_draw(5, "Initializing QNU...");
}

void plymouth_update(u32 percent, const char *status) {
    if (!ply_active) return;
    plymouth_draw(percent, status);
}

void plymouth_tick(void) {
    if (!ply_active) return;
    static u64 last = 0;
    u64 now = pit_get_ticks();
    if (now - last < 8) return;  // ~80ms per spinner step at 100 Hz
    last = now;
    ply_frame = (ply_frame + 1) % BRANDING_SPINNER_FRAMES;
    i32 s = BRANDING_SPINNER_SIZE;
    ply_background_patch(ply_spin_cx - 4, ply_spin_cy - 4,
                         ply_spin_cx + s + 4, ply_spin_cy + s + 4);
    draw_art(branding_spinner_frames[ply_frame], s, ply_spin_cx, ply_spin_cy, 1);
    gfx_swap_rect(ply_spin_cx - 4, ply_spin_cy - 4, s + 8, s + 8);
}

void plymouth_finish(void) {
    if (!ply_active) return;
    plymouth_draw(100, "Ready.");
    u32 w = gfx_width();
    u32 h = gfx_height();
    for (i32 step = 0; step < 4; step++) {
        gfx_fill_rect_alpha(0, 0, (i32)w, (i32)h, 0x55101114u);
        gfx_swap();
    }
    ply_active = false;
}
