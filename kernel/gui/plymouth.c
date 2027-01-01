// kernel/gui/plymouth.c: QNU boot splash matching the #101114 / #A5B4FC / #A78BFA design system.
#include <qnu/gui.h>
#include <qnu/gfx.h>
#include <qnu/console.h>

static bool ply_active = false;
static u32 ply_frame = 0;

static void plymouth_draw(u32 percent, const char *status) {
    u32 w = gfx_width();
    u32 h = gfx_height();
    if (w == 0 || h == 0) return;

    i32 cx = (i32)(w / 2);
    i32 cy = (i32)(h / 2) - 42;

    // Clean industrial #101114 -> #14161D background
    gfx_fill_gradient_v(0, 0, (i32)w, (i32)h, 0x101114u, 0x15171Eu);

    // Subtle precision dot grid (Nothing OS / Teenage Engineering touch)
    for (i32 gy = 32; gy < (i32)h; gy += 48) {
        for (i32 gx = 32; gx < (i32)w; gx += 48) {
            gfx_blend_pixel(gx, gy, 0x14A5B4FCu);
        }
    }

    // Restrained periwinkle radial halo behind the QNU mark
    i32 gr = 104;
    for (i32 dy = -gr; dy <= gr; dy++) {
        for (i32 dx = -gr; dx <= gr; dx++) {
            i32 d2 = dx * dx + dy * dy;
            if (d2 < gr * gr) {
                i32 rem = gr * gr - d2;
                u32 f = (u32)(rem * 255 / (gr * gr));
                u32 a = (28u * f * f) / (255u * 255u);
                if (a > 0) gfx_blend_pixel(cx + dx, cy + dy, (a << 24) | 0xA5B4FCu);
            }
        }
    }

    // Crisp QNU emblem
    gui_draw_qnu_logo(cx, cy, 34, 0xA5B4FCu, 0x101114u);

    // Wordmark & tagline
    gui_draw_text_center(cx, cy + 56, "QNU", 0xFFF3F4F6u, 2);
    gui_draw_text_center(cx, cy + 92, "A different foundation. A new computing experience.", 0xFF9296A3u, 1);

    // Minimalist segmented progress bar
    if (percent > 100) percent = 100;
    i32 bar_w = 280;
    i32 bar_h = 4;
    i32 bx = cx - bar_w / 2;
    i32 by = cy + 132;
    gfx_fill_rounded_rect(bx, by, bar_w, bar_h, 2, 0xFF20232Bu);
    i32 fill_w = (bar_w * (i32)percent) / 100;
    if (fill_w > 2) {
        gfx_fill_rounded_gradient_v(bx, by, fill_w, bar_h, 2, 0xFFA5B4FCu, 0xFFA78BFAu);
    }

    // Subtle status label
    if (status && status[0]) {
        gui_draw_text_center(cx, by + 18, status, 0xFF9296A3u, 1);
    }

    // Minimal footer
    gui_draw_text_center(cx, (i32)h - 32, "QNU 0.2  •  x86_64  •  UEFI / Limine", 0x559296A3u, 1);

    ply_frame++;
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
