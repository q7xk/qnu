// kernel/gui/gui_icons.c: crisp procedural macOS-style icons and cursor rendering.
#include <qnu/gui.h>
#include <qnu/gfx.h>

static void draw_thick_line(i32 x0, i32 y0, i32 x1, i32 y1, i32 r, u32 argb) {
    i32 dx = x1 > x0 ? x1 - x0 : x0 - x1;
    i32 dy = y1 > y0 ? y1 - y0 : y0 - y1;
    i32 steps = dx > dy ? dx : dy;
    if (steps == 0) {
        gfx_fill_circle(x0, y0, r, argb);
        return;
    }
    for (i32 i = 0; i <= steps; i++) {
        i32 px = x0 + (x1 - x0) * i / steps;
        i32 py = y0 + (y1 - y0) * i / steps;
        if (r <= 0) gfx_blend_pixel(px, py, argb);
        else gfx_fill_circle(px, py, r, argb);
    }
}

void gui_draw_qnu_logo(i32 cx, i32 cy, i32 radius, u32 accent, u32 bg_cutout) {
    (void)bg_cutout;
    i32 outer_r = radius;
    i32 inner_r = radius - (radius / 3 + 2);
    if (inner_r < 4) inner_r = 4;
    i32 glow_r = radius + 18;
    u32 rgb = accent & 0x00FFFFFFu;

    for (i32 dy = -glow_r; dy <= glow_r; dy++) {
        for (i32 dx = -glow_r; dx <= glow_r; dx++) {
            i32 d2 = dx * dx + dy * dy;
            if (d2 <= outer_r * outer_r && d2 >= inner_r * inner_r) {
                gfx_blend_pixel(cx + dx, cy + dy, 0xFF000000u | rgb);
            } else if (d2 > outer_r * outer_r && d2 <= glow_r * glow_r) {
                // Soft smooth outer halo glow with zero banding
                i32 span = glow_r * glow_r - outer_r * outer_r;
                i32 rem = glow_r * glow_r - d2;
                u32 a = (u32)(rem * rem) / (u32)(span > 0 ? span : 1);
                a = (a * 72u) / (u32)(span > 0 ? span : 1);
                if (a > 0) gfx_blend_pixel(cx + dx, cy + dy, (a << 24) | rgb);
            }
        }
    }
    // Clean diagonal tail of the Q
    i32 t = radius / 6;
    if (t < 3) t = 3;
    draw_thick_line(cx + radius / 4, cy + radius / 4, cx + radius - 1, cy + radius - 1, t, 0xFF000000u | rgb);
}

void gui_draw_icon_terminal(i32 x, i32 y, i32 size) {
    i32 r = size / 4;
    gfx_fill_rounded_gradient_v(x, y, size, size, r, 0xFF2B3242u, 0xFF141821u);
    gfx_stroke_rounded_rect(x, y, size, size, r, 0x55FFFFFFu);
    // Subtle top bar tint
    gfx_fill_rounded_rect(x + 2, y + 2, size - 4, size / 5, r - 2, 0x22FFFFFFu);
    // Tiny macOS dots
    i32 dy = y + size / 8 + 1;
    gfx_fill_circle(x + size / 5, dy, 2, 0xFFFF5F56u);
    gfx_fill_circle(x + size / 5 + 7, dy, 2, 0xFFFFBD2Eu);
    gfx_fill_circle(x + size / 5 + 14, dy, 2, 0xFF27C93Fu);
    // ">_" prompt
    i32 px = x + size / 4;
    i32 py = y + size / 2 + 2;
    draw_thick_line(px, py - 8, px + 9, py, 2, 0xFF6EF2A5u);
    draw_thick_line(px + 9, py, px, py + 8, 2, 0xFF6EF2A5u);
    gfx_fill_rounded_rect(px + 15, py + 5, size / 3 - 4, 4, 2, 0xFFEAF2FFu);
}

void gui_draw_icon_editor(i32 x, i32 y, i32 size) {
    i32 r = size / 4;
    gfx_fill_rounded_gradient_v(x, y, size, size, r, 0xFF3A3F62u, 0xFF1B1D2Bu);
    gfx_stroke_rounded_rect(x, y, size, size, r, 0x55FFFFFFu);
    // Editor page with folded corner
    i32 pad = size / 5;
    i32 pw = size - pad * 2;
    i32 ph = size - pad * 2;
    gfx_fill_rounded_rect(x + pad, y + pad, pw, ph, 4, 0xFFF4F7FDu);
    gfx_fill_rect((u32)(x + pad + pw - 9), (u32)(y + pad), 9, 9, 0xFFC9D2E8u);
    // "< >" code brackets
    i32 cy = y + size / 2 + 1;
    i32 lx = x + pad + 7;
    i32 rx = x + size - pad - 7;
    draw_thick_line(lx + 5, cy - 7, lx, cy, 2, 0xFF6366F1u);
    draw_thick_line(lx, cy, lx + 5, cy + 7, 2, 0xFF6366F1u);
    draw_thick_line(rx - 5, cy - 7, rx, cy, 2, 0xFF6366F1u);
    draw_thick_line(rx, cy, rx - 5, cy + 7, 2, 0xFF6366F1u);
    // Syntax-colored lines between brackets
    i32 mx = x + size / 2;
    gfx_fill_rounded_rect(mx - 8, cy - 8, 16, 3, 1, 0xFFA78BFAu);
    gfx_fill_rounded_rect(mx - 10, cy - 1, 20, 3, 1, 0xFF34D399u);
    gfx_fill_rounded_rect(mx - 6, cy + 6, 12, 3, 1, 0xFFFBBF24u);
}

void gui_draw_icon_docs(i32 x, i32 y, i32 size) {
    i32 r = size / 4;
    gfx_fill_rounded_gradient_v(x, y, size, size, r, 0xFF5DA8FFu, 0xFF2464D9u);
    gfx_stroke_rounded_rect(x, y, size, size, r, 0x55FFFFFFu);
    // White page inside
    i32 pad = size / 5;
    i32 pw = size - pad * 2;
    i32 ph = size - pad * 2 + 2;
    gfx_fill_rounded_rect(x + pad, y + pad - 1, pw, ph, 5, 0xFFF4F7FDu);
    // Header line + body lines
    i32 lx = x + pad + 5;
    i32 ly = y + pad + 6;
    gfx_fill_rounded_rect(lx, ly, pw - 10, 4, 2, 0xFF2F6EE5u);
    gfx_fill_rounded_rect(lx, ly + 9, pw - 12, 3, 1, 0xFFA7BCDDu);
    gfx_fill_rounded_rect(lx, ly + 15, pw - 10, 3, 1, 0xFFA7BCDDu);
    gfx_fill_rounded_rect(lx, ly + 21, pw - 18, 3, 1, 0xFFA7BCDDu);
}

void gui_draw_icon_settings(i32 x, i32 y, i32 size) {
    i32 r = size / 4;
    gfx_fill_rounded_gradient_v(x, y, size, size, r, 0xFF7D8596u, 0xFF424857u);
    gfx_stroke_rounded_rect(x, y, size, size, r, 0x55FFFFFFu);
    i32 cx = x + size / 2;
    i32 cy = y + size / 2;
    i32 outer = size / 3 - 1;
    // 8 gear teeth
    for (i32 i = 0; i < 8; i++) {
        // Cardinal & diagonal offsets
        static const i8 dx[8] = { 0, 7, 10, 7, 0, -7, -10, -7 };
        static const i8 dy[8] = { -10, -7, 0, 7, 10, 7, 0, -7 };
        i32 tx = cx + (dx[i] * (outer + 2)) / 10;
        i32 ty = cy + (dy[i] * (outer + 2)) / 10;
        gfx_fill_circle(tx, ty, size / 11 + 1, 0xFFE8ECF4u);
    }
    gfx_fill_circle(cx, cy, outer - 1, 0xFFE8ECF4u);
    gfx_fill_circle(cx, cy, outer / 2, 0xFF4E5566u);
    gfx_fill_circle(cx, cy, outer / 4, 0xFFD2D8E6u);
}

void gui_draw_icon_back(i32 cx, i32 cy, u32 argb) {
    draw_thick_line(cx + 3, cy - 6, cx - 3, cy, 1, argb);
    draw_thick_line(cx - 3, cy, cx + 3, cy + 6, 1, argb);
}

void gui_draw_icon_wifi(i32 cx, i32 cy, bool connected, u32 argb) {
    u32 col = connected ? argb : ((0x77u << 24) | (argb & 0x00FFFFFFu));
    // Dot
    gfx_fill_circle(cx, cy + 5, 1, col);
    // Small arc
    for (i32 dx = -3; dx <= 3; dx++) {
        i32 dy = (dx * dx) / 6;
        gfx_blend_pixel(cx + dx, cy + 1 + dy, col);
        gfx_blend_pixel(cx + dx, cy + 2 + dy, col);
    }
    // Medium arc
    for (i32 dx = -6; dx <= 6; dx++) {
        i32 dy = (dx * dx) / 10;
        gfx_blend_pixel(cx + dx, cy - 3 + dy, col);
    }
    // Large arc
    for (i32 dx = -8; dx <= 8; dx++) {
        i32 dy = (dx * dx) / 13;
        gfx_blend_pixel(cx + dx, cy - 6 + dy, col);
    }
    if (!connected) {
        draw_thick_line(cx - 6, cy - 6, cx + 6, cy + 6, 0, 0xEEFF6B6Bu);
    }
}

void gui_draw_icon_ethernet(i32 cx, i32 cy, bool connected, u32 argb) {
    u32 col = connected ? argb : ((0x77u << 24) | (argb & 0x00FFFFFFu));
    gfx_stroke_rounded_rect(cx - 6, cy - 5, 12, 9, 2, col);
    gfx_fill_rect_alpha(cx - 2, cy + 4, 4, 2, col);
    gfx_fill_rect_alpha(cx - 4, cy - 2, 2, 3, col);
    gfx_fill_rect_alpha(cx - 1, cy - 2, 2, 3, col);
    gfx_fill_rect_alpha(cx + 2, cy - 2, 2, 3, col);
}

void gui_draw_icon_bluetooth(i32 cx, i32 cy, bool active, u32 argb) {
    u32 col = active ? 0xFF66B2FFu : ((0x88u << 24) | (argb & 0x00FFFFFFu));
    draw_thick_line(cx, cy - 7, cx, cy + 7, 0, col);
    draw_thick_line(cx, cy - 7, cx + 4, cy - 3, 0, col);
    draw_thick_line(cx + 4, cy - 3, cx - 4, cy + 4, 0, col);
    draw_thick_line(cx, cy + 7, cx + 4, cy + 3, 0, col);
    draw_thick_line(cx + 4, cy + 3, cx - 4, cy - 4, 0, col);
}

void gui_draw_icon_power(i32 cx, i32 cy, u32 argb) {
    // Open ring with vertical stem at top
    for (i32 deg = 0; deg < 36; deg++) {
        // Leave gap around top (deg 7..11 out of 36 starting from 3 o'clock? Use simple table)
        if (deg >= 25 && deg <= 29) continue;
        // Lookup approx unit circle * 6
        static const i8 sx[36] = {
            6,6,6,5,5,4,3,2,1,0,-1,-2,-3,-4,-5,-5,-6,-6,
            -6,-6,-6,-5,-5,-4,-3,-2,-1,0,1,2,3,4,5,5,6,6
        };
        static const i8 sy[36] = {
            0,1,2,3,4,5,5,6,6,6,6,6,5,5,4,3,2,1,
            0,-1,-2,-3,-4,-5,-5,-6,-6,-6,-6,-6,-5,-5,-4,-3,-2,-1
        };
        gfx_blend_pixel(cx + sx[deg], cy + sy[deg], argb);
        gfx_blend_pixel(cx + (sx[deg] * 5) / 6, cy + (sy[deg] * 5) / 6, argb);
    }
    gfx_fill_rect_alpha(cx - 1, cy - 8, 2, 7, argb);
}

void gui_draw_icon_restart(i32 cx, i32 cy, u32 argb) {
    for (i32 deg = 0; deg < 36; deg++) {
        if (deg >= 29 && deg <= 33) continue;
        static const i8 sx[36] = {
            6,6,6,5,5,4,3,2,1,0,-1,-2,-3,-4,-5,-5,-6,-6,
            -6,-6,-6,-5,-5,-4,-3,-2,-1,0,1,2,3,4,5,5,6,6
        };
        static const i8 sy[36] = {
            0,1,2,3,4,5,5,6,6,6,6,6,5,5,4,3,2,1,
            0,-1,-2,-3,-4,-5,-5,-6,-6,-6,-6,-6,-5,-5,-4,-3,-2,-1
        };
        gfx_blend_pixel(cx + sx[deg], cy + sy[deg], argb);
    }
    // Arrow head near top-right
    gfx_fill_rect_alpha(cx + 3, cy - 7, 4, 2, argb);
    gfx_fill_rect_alpha(cx + 5, cy - 6, 2, 4, argb);
}

void gui_draw_icon_sidebar(i32 cx, i32 cy, i32 which, u32 argb) {
    switch (which) {
        case 0: // Language globe
            gfx_stroke_rounded_rect(cx - 7, cy - 7, 14, 14, 7, argb);
            gfx_fill_rect_alpha(cx - 7, cy, 14, 1, argb);
            gfx_stroke_rounded_rect(cx - 3, cy - 7, 6, 14, 3, argb);
            break;
        case 1: // Keyboard
            gfx_stroke_rounded_rect(cx - 8, cy - 5, 16, 10, 2, argb);
            for (i32 i = -5; i <= 4; i += 3) {
                gfx_fill_rect_alpha(cx + i, cy - 2, 2, 2, argb);
                gfx_fill_rect_alpha(cx + i, cy + 1, 2, 2, argb);
            }
            break;
        case 2: // Display monitor
            gfx_stroke_rounded_rect(cx - 8, cy - 6, 16, 10, 2, argb);
            gfx_fill_rect_alpha(cx - 1, cy + 4, 2, 3, argb);
            gfx_fill_rect_alpha(cx - 4, cy + 7, 8, 1, argb);
            break;
        case 3: // Date & Time clock
            gfx_stroke_rounded_rect(cx - 7, cy - 7, 14, 14, 7, argb);
            gfx_fill_rect_alpha(cx, cy - 4, 1, 5, argb);
            gfx_fill_rect_alpha(cx, cy, 4, 1, argb);
            break;
        default: // About info 'i'
            gfx_stroke_rounded_rect(cx - 7, cy - 7, 14, 14, 7, argb);
            gfx_fill_rect_alpha(cx - 1, cy - 4, 2, 2, argb);
            gfx_fill_rect_alpha(cx - 1, cy - 1, 2, 5, argb);
            break;
    }
}

void gui_draw_cursor(i32 x, i32 y) {
    // Classic crisp macOS arrow pointer with shadow, dark border, and white interior.
    static const char *shape[16] = {
        "X               ",
        "XX              ",
        "X.X             ",
        "X..X            ",
        "X...X           ",
        "X....X          ",
        "X.....X         ",
        "X......X        ",
        "X.......X       ",
        "X........X      ",
        "X.....XXXXX     ",
        "X..X..X         ",
        "X.X X..X        ",
        "XX   X..X       ",
        "X    X..X       ",
        "      XX        ",
    };
    for (i32 r = 0; r < 16; r++) {
        for (i32 c = 0; c < 16; c++) {
            char ch = shape[r][c];
            if (ch != ' ') {
                gfx_blend_pixel(x + c + 1, y + r + 2, 0x55000000u);
            }
        }
    }
    for (i32 r = 0; r < 16; r++) {
        for (i32 c = 0; c < 16; c++) {
            char ch = shape[r][c];
            if (ch == 'X') gfx_blend_pixel(x + c, y + r, 0xFF0A0D12u);
            else if (ch == '.') gfx_blend_pixel(x + c, y + r, 0xFFFFFFFFu);
        }
    }
}
