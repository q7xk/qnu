// kernel/gui/gui_terra.c: Terra desktop shell translated from the Flutter design
// into native QNU drawing code (C renderer, Rust text formatters, Zig wallpaper).
//
// Reference canvas: 1920x1080. All geometry is uniformly scaled and centered so
// the same composition renders faithfully on smaller framebuffers.
#include <qnu/gui.h>
#include <qnu/gui_terra.h>
#include <qnu/gfx.h>
#include <qnu/rtc.h>
#include <qnu/pci.h>

/* ---- Terra color scheme (extracted from Flutter Schemes-*) ---- */
#define T_SURFACE       0xFF13140Du /* Schemes-Surface */
#define T_ON_SURFACE    0xFFE5E3D6u /* Schemes-On-Surface */
#define T_ON_VAR        0xFFC8C7B7u /* Schemes-On-Surface-Variant */
#define T_PRIMARY       0xFFC3CD7Cu /* Schemes-Primary */
#define T_OUTLINE_VAR   0xFF47483Bu /* Schemes-Outline-Variant */
#define T_CONTAINER     0xFF202018u /* Schemes-Surface-Container */
#define T_TILE_1        0xFFDDE9A4u
#define T_TILE_2        0xFFBFE3DCu
#define T_TILE_3        0xFFCAD7C3u
#define T_TILE_4        0xFFEBD0EEu
#define T_TILE_5        0xFFF4CAD2u
#define T_TILE_6        0xFFF1D99Au

typedef struct { i32 x, y, w, h; } tr_rect_t;
static bool tr_pt(tr_rect_t r, i32 px, i32 py) {
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}

/* ---- Uniform scale from 1920x1080 design space ---- */
static i32 u1000 = 1000, ox = 0, oy = 0;
static i32 ts(i32 v) { return (v * u1000) / 1000; }
static i32 tx(i32 v) { return ox + ts(v); }
static i32 ty(i32 v) { return oy + ts(v); }
static i32 font_scale(i32 design_px) { i32 s = (ts(design_px) + 8) / 16; return s < 1 ? 1 : (s > 10 ? 10 : s); }

void terra_layout_init(u32 w, u32 h) {
    i32 sx = (w * 1000) / 1920;
    i32 sy = (h * 1000) / 1080;
    u1000 = sx < sy ? sx : sy;
    if (u1000 < 250) u1000 = 250;
    ox = ((i32)w - ts(1920)) / 2;
    oy = ((i32)h - ts(1080)) / 2;
}
i32 terra_bar_h(void) { return ts(60) > 32 ? ts(60) : 32; }
i32 terra_dock_top(void) { return (i32)gfx_height() - ts(25) - ts(78); }

extern void terra_wallpaper_zig(u32 *buf, u32 width, u32 height, u32 stride);
void terra_draw_wallpaper(u32 *buf, u32 w, u32 h, u32 stride) {
    terra_wallpaper_zig(buf, w, h, stride);
}

/* ---- Cached hit rectangles / state ---- */
static i32 tr_popover = 0; /* 0 none, 1 notif, 2 status, 3 weather */
static tr_rect_t r_popover = {0, 0, 0, 0};
static tr_rect_t r_ws[TERRA_WORKSPACES], r_notif, r_status, r_weather;
static tr_rect_t r_launcher, r_app[TERRA_DOCK_APPS];
static i32 pending_action = TERRA_ACT_NONE;
static const char *APP_NAMES[TERRA_DOCK_APPS] = {
    "Settings", "Terminal", "Documentation", "Applications", "System Monitor", "Power"
};

/* ---- Procedural icons (scaled from design units) ---- */
static void draw_terra_mark(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 r = sz / 2;
    gfx_stroke_rounded_rect(cx - r, cy - r, sz, sz, sz / 4, fg);
    gfx_fill_circle(cx - sz / 5, cy - sz / 5, sz / 10, fg);
    gfx_fill_circle(cx + sz / 5, cy + sz / 5, sz / 10, fg);
    gfx_draw_line(cx - sz / 6, cy + sz / 6, cx + sz / 6, cy - sz / 6, fg);
}
static void draw_launcher_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 cell = sz / 7, gap = sz / 14;
    for (i32 row = 0; row < 3; row++)
        for (i32 col = 0; col < 3; col++)
            if ((row + col) % 2 == 0 || row == 1)
                gfx_fill_rounded_rect(cx - sz / 2 + col * (cell + gap),
                                      cy - sz / 2 + row * (cell + gap), cell, cell, cell / 3, fg);
}
static void draw_gear_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 r = sz / 3;
    i32 t = sz / 7;
    gfx_fill_rect_alpha(cx - t / 2, cy - sz / 2, t, sz, fg);
    gfx_fill_rect_alpha(cx - sz / 2, cy - t / 2, sz, t, fg);
    gfx_fill_rect_alpha(cx - sz / 3, cy - sz / 3, (sz * 2) / 3, (sz * 2) / 3, fg);
    gfx_fill_circle(cx, cy, r, fg);
    gfx_fill_circle(cx, cy, r / 2, T_TILE_1);
}
static void draw_terminal_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 t = sz / 9; if (t < 1) t = 1;
    gfx_draw_line(cx - sz / 3, cy - sz / 4, cx - sz / 12, cy, fg);
    gfx_draw_line(cx - sz / 12, cy, cx - sz / 3, cy + sz / 4, fg);
    gfx_fill_rect_alpha(cx + sz / 6, cy + sz / 5, sz / 4, t, fg);
}
static void draw_docs_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 w = sz * 2 / 3, h = sz * 5 / 6;
    gfx_stroke_rounded_rect(cx - w / 2, cy - h / 2, w, h, sz / 10, fg);
    for (i32 i = 0; i < 3; i++)
        gfx_fill_rect_alpha(cx - w / 2 + sz / 7, cy - h / 4 + i * (sz / 5), w - sz / 3, sz / 12, fg);
}
static void draw_apps_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 cell = sz / 3, gap = sz / 10;
    for (i32 r = 0; r < 2; r++)
        for (i32 c = 0; c < 2; c++)
            gfx_fill_rounded_rect(cx - cell - gap / 2 + c * (cell + gap),
                                  cy - cell - gap / 2 + r * (cell + gap), cell, cell, cell / 4, fg);
}
static void draw_monitor_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 h = sz * 2 / 3, w = sz * 3 / 4;
    gfx_fill_rect_alpha(cx - w / 2, cy + h / 2 - 2, w, 2, fg);
    gfx_fill_rounded_rect(cx - w / 2 + 2, cy - h / 6, sz / 6, h / 2 + h / 6, 2, fg);
    gfx_fill_rounded_rect(cx - sz / 12, cy - h / 3, sz / 6, h / 2 + h / 3, 2, fg);
    gfx_fill_rounded_rect(cx + sz / 6, cy - h / 2, sz / 6, h / 2 + h / 2, 2, fg);
}
static void draw_power_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    gfx_fill_rect_alpha(cx - sz / 14, cy - sz / 2, sz / 7, sz / 2, fg);
    gfx_stroke_rounded_rect(cx - sz / 3, cy - sz / 4, sz * 2 / 3, sz * 3 / 4, sz / 3, fg);
}
static void draw_bell_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 r = sz / 3;
    gfx_fill_circle(cx, cy - sz / 8, r, fg);
    gfx_fill_rect_alpha(cx - r, cy - sz / 8, r * 2, r, fg);
    gfx_fill_rect_alpha(cx - r - 2, cy + r - 2, (r + 2) * 2, sz / 10, fg);
    gfx_fill_circle(cx, cy + r + sz / 10, sz / 10, fg);
}
static void draw_wifi_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    for (i32 i = 0; i < 3; i++) {
        i32 r = sz / 2 - i * (sz / 6);
        gfx_stroke_rounded_rect(cx - r, cy - r + sz / 4, r * 2, r * 2, r, fg);
    }
    gfx_fill_circle(cx, cy + sz / 3, sz / 10, fg);
}
static void draw_volume_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    gfx_fill_rect_alpha(cx - sz / 3, cy - sz / 8, sz / 5, sz / 4, fg);
    gfx_draw_line(cx - sz / 5, cy - sz / 8, cx - sz / 10, cy - sz / 3, fg);
    gfx_draw_line(cx - sz / 10, cy - sz / 3, cx - sz / 10, cy + sz / 3, fg);
    gfx_draw_line(cx - sz / 10, cy + sz / 3, cx - sz / 5, cy + sz / 8, fg);
    gfx_stroke_rounded_rect(cx + sz / 10, cy - sz / 4, sz / 5, sz / 2, sz / 10, fg);
}
static void draw_battery_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    i32 w = sz * 3 / 4, h = sz / 2;
    gfx_stroke_rounded_rect(cx - w / 2, cy - h / 2, w, h, sz / 10, fg);
    gfx_fill_rect_alpha(cx + w / 2, cy - h / 6, sz / 10, h / 3, fg);
    i32 fillw = (w * 84) / 100 - sz / 10;
    if (fillw < 2) fillw = 2;
    gfx_fill_rounded_rect(cx - w / 2 + sz / 10, cy - h / 2 + sz / 10, fillw, h - sz / 5, sz / 12, fg);
}
static void draw_suncloud_icon(i32 cx, i32 cy, i32 sz, u32 fg) {
    gfx_fill_circle(cx - sz / 6, cy - sz / 6, sz / 5, fg);
    gfx_fill_rounded_rect(cx - sz / 3, cy - sz / 8, sz * 2 / 3, sz / 2, sz / 5, fg);
    gfx_fill_circle(cx - sz / 6, cy + sz / 10, sz / 5, fg);
    gfx_fill_circle(cx + sz / 6, cy + sz / 10, sz / 5, fg);
}
static void draw_app_icon(i32 idx, i32 cx, i32 cy, i32 sz, u32 fg) {
    switch (idx) {
        case 0: draw_gear_icon(cx, cy, sz, fg); break;
        case 1: draw_terminal_icon(cx, cy, sz, fg); break;
        case 2: draw_docs_icon(cx, cy, sz, fg); break;
        case 3: draw_apps_icon(cx, cy, sz, fg); break;
        case 4: draw_monitor_icon(cx, cy, sz, fg); break;
        default: draw_power_icon(cx, cy, sz, fg); break;
    }
}

/* ---- Top bar (Flutter: 1920x60, #13140D) ---- */
static void render_top_bar(const terra_ctx_t *ctx) {
    u32 w = gfx_width();
    i32 bh = terra_bar_h();
    gfx_fill_rect_alpha(0, 0, (i32)w, bh, T_SURFACE);

    /* Left: logo + "Terra" + workspace pill */
    i32 left_y = (bh - ts(44)) / 2;
    draw_terra_mark(tx(26) + ts(12), left_y + ts(22), ts(22), T_PRIMARY);
    i32 brand_sc = font_scale(21);
    i32 brand_x = tx(26) + ts(24) + ts(10);
    gui_draw_text(brand_x, left_y + (ts(44) - 16 * brand_sc) / 2, "Terra", T_ON_SURFACE, brand_sc);

    i32 ws_x = brand_x + gui_text_width("Terra", brand_sc) + ts(16);
    i32 ws_y = left_y + (ts(44) - ts(24)) / 2;
    i32 ws_pill_h = ts(24);
    i32 dot_x = ws_x;
    for (i32 i = 0; i < TERRA_WORKSPACES; i++) {
        i32 dw = (i == ctx->workspace) ? ts(17) : ts(6);
        r_ws[i] = (tr_rect_t){ dot_x - ts(4), ws_y - ts(4), dw + ts(8), ws_pill_h + ts(8) };
        gfx_fill_rounded_rect(dot_x, ws_y + (ws_pill_h - ts(6)) / 2, dw, ts(6), ts(3),
                              i == ctx->workspace ? T_PRIMARY : T_OUTLINE_VAR);
        dot_x += dw + ts(8);
    }

    /* Center: "Sat, Jan 1 · 14:30" */
    rtc_time_t rt; rtc_get_display_time(&rt);
    char dshort[32], chhmm[16];
    terra_date_short(dshort, sizeof(dshort), rt.year, rt.month, rt.day);
    terra_clock(chhmm, sizeof(chhmm), rt.hour, rt.minute);
    i32 csc = font_scale(15);
    i32 cw = gui_text_width(dshort, csc) + ts(11) + ts(3) + ts(11) + gui_text_width(chhmm, csc);
    i32 cx = ((i32)w - cw) / 2;
    i32 cy = (bh - 16 * csc) / 2;
    gui_draw_text(cx, cy, dshort, T_ON_VAR, csc);
    i32 sep_x = cx + gui_text_width(dshort, csc) + ts(11);
    gfx_fill_circle(sep_x + ts(1) + 1, bh / 2 - 1, ts(2) < 1 ? 1 : ts(2), T_OUTLINE_VAR);
    gui_draw_text(sep_x + ts(3) + ts(11), cy, chhmm, T_ON_SURFACE, csc);

    /* Right: notification pill (45x42) + status pill */
    i32 status_w = ts(137), status_h = ts(42);
    i32 status_x = (i32)w - ts(48) - status_w;
    i32 status_y = (bh - status_h) / 2;
    r_status = (tr_rect_t){ status_x, status_y, status_w, status_h };
    bool shov = tr_pt(r_status, ctx->mx, ctx->my);
    gfx_fill_rounded_rect(status_x, status_y, status_w, status_h, status_h / 2,
                          shov ? 0xFF2C2C22u : T_CONTAINER);
    draw_wifi_icon(status_x + ts(12) + ts(9), status_y + status_h / 2, ts(19), T_ON_SURFACE);
    draw_volume_icon(status_x + ts(12) + ts(19) + ts(10) + ts(9), status_y + status_h / 2, ts(19), T_ON_SURFACE);
    draw_battery_icon(status_x + ts(12) + ts(19) + ts(10) + ts(19) + ts(10) + ts(10), status_y + status_h / 2, ts(21), T_ON_SURFACE);
    i32 pct_x = status_x + status_w - ts(12) - gui_text_width("84%", font_scale(14));
    gui_draw_text(pct_x, status_y + (status_h - 16 * font_scale(14)) / 2, "84%", T_ON_SURFACE, font_scale(14));

    i32 notif_w = ts(45);
    i32 notif_x = status_x - ts(8) - notif_w;
    r_notif = (tr_rect_t){ notif_x, status_y, notif_w, status_h };
    bool nhov = tr_pt(r_notif, ctx->mx, ctx->my);
    gfx_fill_rounded_rect(notif_x, status_y, notif_w, status_h, status_h / 2,
                          nhov ? 0xFF2C2C22u : T_CONTAINER);
    draw_bell_icon(notif_x + ts(10) + ts(11), status_y + ts(10) + ts(11), ts(22), T_ON_SURFACE);
    gfx_fill_circle(notif_x + ts(31), status_y + ts(11), ts(3), T_PRIMARY);
}

/* ---- Big clock + date + weather pill at (108, 245) ---- */
static void render_clock_widget(const terra_ctx_t *ctx) {
    i32 slide = ((1000 - ctx->enter_anim) * ts(28)) / 1000;
    i32 x = tx(108), y = ty(245) + slide;

    rtc_time_t rt; rtc_get_display_time(&rt);
    char dspaced[96], chhmm[16];
    terra_date_spaced(dspaced, sizeof(dspaced), rt.year, rt.month, rt.day);
    terra_clock(chhmm, sizeof(chhmm), rt.hour, rt.minute);

    gui_draw_text(x + ts(2), y, dspaced, T_PRIMARY, font_scale(14));

    /* 126px clock with tight letter spacing (-7 in Flutter) */
    i32 big_sc = font_scale(126);
    i32 advance = 8 * big_sc - ts(7);
    if (advance < 8 * big_sc / 2) advance = 8 * big_sc / 2;
    i32 cx = x;
    i32 cy = y + ts(17);
    for (const char *p = chhmm; *p; p++) {
        if (*p != ' ') gui_draw_char_cp(cx, cy, (u32)(u8)*p, T_ON_SURFACE, big_sc);
        cx += advance;
    }

    /* Weather pill (42px tall, radius 21) */
    i32 wx = x + ts(2), wy = y + ts(187), wh = ts(42);
    i32 wsc = font_scale(15);
    i32 num_sc = font_scale(17);
    i32 ww = ts(12) + ts(20) + ts(9) + gui_text_width("9°", num_sc) + ts(9) + gui_text_width("Mostly sunny", wsc) + ts(12);
    r_weather = (tr_rect_t){ wx, wy, ww, wh };
    bool whov = tr_pt(r_weather, ctx->mx, ctx->my);
    gfx_fill_rounded_rect(wx, wy, ww, wh, wh / 2, whov ? 0xFF2C2C22u : T_CONTAINER);
    draw_suncloud_icon(wx + ts(12) + ts(10), wy + wh / 2, ts(20), T_PRIMARY);
    i32 tx1 = wx + ts(12) + ts(20) + ts(9);
    gui_draw_text(tx1, wy + (wh - 16 * num_sc) / 2, "9°", T_ON_SURFACE, num_sc);
    gui_draw_text(tx1 + gui_text_width("9°", num_sc) + ts(9), wy + (wh - 16 * wsc) / 2,
                  "Mostly sunny", T_ON_VAR, wsc);
}

static void draw_notification_panel(i32 sw, i32 bh) {
    i32 pw = ts(320), ph = ts(210);
    i32 px = (i32)sw - ts(48) - ts(137) - ts(8) - pw;
    i32 py = bh + ts(8);
    r_popover = (tr_rect_t){ px, py, pw, ph };
    gfx_draw_shadow(px, py + ts(2), pw, ph, ts(18), 0, 40);
    gfx_fill_rounded_rect(px, py, pw, ph, ts(18), T_CONTAINER);
    gfx_stroke_rounded_rect(px, py, pw, ph, ts(18), T_OUTLINE_VAR);
    gui_draw_text(px + ts(16), py + ts(16), "Notifications", T_ON_SURFACE, font_scale(15));
    gui_draw_text(px + ts(16), py + ts(46), "No new notifications", T_ON_VAR, font_scale(14));
    gfx_fill_rect_alpha(px + ts(16), py + ts(78), pw - ts(32), 1, T_OUTLINE_VAR);
    gui_draw_text(px + ts(16), py + ts(92), "Welcome to Terra desktop", T_ON_SURFACE, font_scale(14));
    gui_draw_text(px + ts(16), py + ts(116), "Your QNU workspace is ready.", T_ON_VAR, font_scale(13));
    gui_draw_text(px + ts(16), py + ts(158), "Tip: click the dock to open apps.", T_PRIMARY, font_scale(13));
}

static void draw_status_panel(i32 sw, i32 bh) {
    i32 pw = ts(300), ph = ts(180);
    i32 px = (i32)sw - ts(48) - pw;
    i32 py = bh + ts(8);
    r_popover = (tr_rect_t){ px, py, pw, ph };
    gfx_draw_shadow(px, py + ts(2), pw, ph, ts(18), 0, 40);
    gfx_fill_rounded_rect(px, py, pw, ph, ts(18), T_CONTAINER);
    gfx_stroke_rounded_rect(px, py, pw, ph, ts(18), T_OUTLINE_VAR);
    gui_draw_text(px + ts(16), py + ts(16), "Quick settings", T_ON_SURFACE, font_scale(15));

    bool eth = pci_has_ethernet(), wifi = pci_has_wifi(), bt = pci_has_bluetooth();
    gfx_fill_rounded_rect(px + ts(16), py + ts(46), pw - ts(32), ts(34), ts(10), T_SURFACE);
    draw_wifi_icon(px + ts(32), py + ts(63), ts(18), (wifi || eth) ? T_PRIMARY : T_ON_VAR);
    gui_draw_text(px + ts(50), py + ts(57), "Network", T_ON_SURFACE, font_scale(14));
    gui_draw_text(px + pw - ts(16) - gui_text_width((wifi || eth) ? "Connected" : "Unavailable", font_scale(13)),
                  py + ts(58), (wifi || eth) ? "Connected" : "Unavailable", (wifi || eth) ? T_PRIMARY : T_ON_VAR, font_scale(13));

    gfx_fill_rounded_rect(px + ts(16), py + ts(88), pw - ts(32), ts(34), ts(10), T_SURFACE);
    draw_battery_icon(px + ts(32), py + ts(105), ts(20), T_PRIMARY);
    gui_draw_text(px + ts(50), py + ts(99), "Battery", T_ON_SURFACE, font_scale(14));
    gui_draw_text(px + pw - ts(16) - gui_text_width("84%", font_scale(13)), py + ts(100), "84%", T_PRIMARY, font_scale(13));

    gfx_fill_rounded_rect(px + ts(16), py + ts(130), pw - ts(32), ts(34), ts(10), T_SURFACE);
    draw_bell_icon(px + ts(32), py + ts(147), ts(18), bt ? T_PRIMARY : T_ON_VAR);
    gui_draw_text(px + ts(50), py + ts(141), "Bluetooth", T_ON_SURFACE, font_scale(14));
    gui_draw_text(px + pw - ts(16) - gui_text_width(bt ? "Detected" : "Absent", font_scale(13)),
                  py + ts(142), bt ? "Detected" : "Absent", bt ? T_PRIMARY : T_ON_VAR, font_scale(13));
}

static void draw_weather_panel(i32 bh) {
    i32 pw = ts(280), ph = ts(128);
    i32 px = tx(108); i32 py = ty(245) + ts(187) + ts(52);
    r_popover = (tr_rect_t){ px, py, pw, ph };
    gfx_draw_shadow(px, py + ts(2), pw, ph, ts(18), 0, 40);
    gfx_fill_rounded_rect(px, py, pw, ph, ts(18), T_CONTAINER);
    gfx_stroke_rounded_rect(px, py, pw, ph, ts(18), T_OUTLINE_VAR);
    draw_suncloud_icon(px + ts(28), py + ts(32), ts(24), T_PRIMARY);
    gui_draw_text(px + ts(54), py + ts(20), "9° Mostly sunny", T_ON_SURFACE, font_scale(15));
    gui_draw_text(px + ts(54), py + ts(46), "Feels like 8° · Local", T_ON_VAR, font_scale(13));
    gui_draw_text(px + ts(18), py + ts(84), "Weather source: mock (no network API)", T_ON_VAR, font_scale(12));
    (void)bh;
}

/* ---- Floating dock at bottom (520x78, radius 39, #13140D, border #47483B) ---- */
static void render_dock_impl(const terra_ctx_t *ctx) {
    static const u32 TILE_COLORS[TERRA_DOCK_APPS] = {
        T_TILE_1, T_TILE_2, T_TILE_3, T_TILE_4, T_TILE_5, T_TILE_6
    };
    static const i32 TILE_RADII[TERRA_DOCK_APPS] = { 20, 30, 16, 27, 30, 21 };

    i32 dw = ts(520), dh = ts(78);
    i32 dx = ((i32)gfx_width() - dw) / 2;
    i32 dy = (i32)gfx_height() - ts(25) - dh;

    gfx_draw_shadow(dx, dy + ts(4), dw, dh, ts(39), ts(3), 38);
    gfx_draw_shadow(dx, dy + ts(1), dw, dh, ts(39), 0, 60);
    gfx_fill_rounded_rect(dx, dy, dw, dh, ts(39), T_SURFACE);
    gfx_stroke_rounded_rect(dx, dy, dw, dh, ts(39), T_OUTLINE_VAR);

    i32 x = dx + ts(13);
    i32 cy = dy + dh / 2;
    i32 lsz = ts(54);
    r_launcher = (tr_rect_t){ x, cy - lsz / 2, ts(56), lsz };
    bool lhov = tr_pt(r_launcher, ctx->mx, ctx->my);
    i32 lhover = lhov ? ts(6) : 0;
    gfx_fill_rounded_rect(x, cy - lsz / 2 - lhover, ts(56), lsz, ts(23), T_PRIMARY);
    draw_launcher_icon(x + ts(28), cy - lhover, ts(27), T_SURFACE);

    x += ts(56) + ts(16);
    gfx_fill_rect_alpha(x, cy - ts(15), ts(1), ts(30), T_OUTLINE_VAR);
    x += ts(1) + ts(16);

    i32 hover_idx = -1;
    for (i32 i = 0; i < TERRA_DOCK_APPS; i++) {
        i32 sz = ts(54);
        r_app[i] = (tr_rect_t){ x, cy - sz / 2, sz, sz };
        bool hov = tr_pt(r_app[i], ctx->mx, ctx->my);
        if (hov) hover_idx = i;
        i32 lift = hov ? ts(8) : 0;
        gfx_fill_rounded_rect(x, cy - sz / 2 - lift, sz, sz, ts(TILE_RADII[i]), TILE_COLORS[i]);
        draw_app_icon(i, x + sz / 2, cy - lift, ts(28), T_SURFACE);
        if (ctx->active_app == i + 1) {
            gfx_fill_circle(x + sz / 2, dy + dh - ts(7), ts(2) < 1 ? 1 : ts(2), T_PRIMARY);
        }
        x += sz + ts(16);
    }

    if (hover_idx >= 0) {
        const char *name = APP_NAMES[hover_idx];
        i32 sc = font_scale(14);
        i32 tw = gui_text_width(name, sc) + ts(24);
        i32 txp = (i32)gfx_width() / 2 - tw / 2;
        i32 typ = dy - ts(38);
        gfx_fill_rounded_rect(txp, typ, tw, ts(28), ts(12), T_CONTAINER);
        gfx_stroke_rounded_rect(txp, typ, tw, ts(28), ts(12), T_OUTLINE_VAR);
        gui_draw_text_center((i32)gfx_width() / 2, typ + (ts(28) - 16 * sc) / 2, name, T_ON_SURFACE, sc);
    } else if (lhov) {
        i32 sc = font_scale(14);
        i32 tw = gui_text_width("Launcher", sc) + ts(24);
        i32 txp = (i32)gfx_width() / 2 - tw / 2;
        i32 typ = dy - ts(38);
        gfx_fill_rounded_rect(txp, typ, tw, ts(28), ts(12), T_CONTAINER);
        gfx_stroke_rounded_rect(txp, typ, tw, ts(28), ts(12), T_OUTLINE_VAR);
        gui_draw_text_center((i32)gfx_width() / 2, typ + (ts(28) - 16 * sc) / 2, "Launcher", T_ON_SURFACE, sc);
    }
}

void terra_handle_click(const terra_ctx_t *ctx) {
    if (!ctx || !ctx->left_pressed) return;
    if (tr_popover != 0 && tr_pt(r_popover, ctx->mx, ctx->my)) return;

    for (i32 i = 0; i < TERRA_WORKSPACES; i++) {
        if (tr_pt(r_ws[i], ctx->mx, ctx->my)) { pending_action = TERRA_ACT_WS_BASE + i; tr_popover = 0; return; }
    }
    if (tr_pt(r_notif, ctx->mx, ctx->my)) { tr_popover = (tr_popover == 1) ? 0 : 1; pending_action = TERRA_ACT_NOTIF; return; }
    if (tr_pt(r_status, ctx->mx, ctx->my)) { tr_popover = (tr_popover == 2) ? 0 : 2; pending_action = TERRA_ACT_STATUS; return; }
    if (ctx->show_desktop && tr_pt(r_weather, ctx->mx, ctx->my)) { tr_popover = (tr_popover == 3) ? 0 : 3; pending_action = TERRA_ACT_WEATHER; return; }
    if (tr_pt(r_launcher, ctx->mx, ctx->my)) { tr_popover = 0; pending_action = TERRA_ACT_LAUNCHER; return; }
    for (i32 i = 0; i < TERRA_DOCK_APPS; i++) {
        if (tr_pt(r_app[i], ctx->mx, ctx->my)) { tr_popover = 0; pending_action = TERRA_ACT_APP_BASE + i; return; }
    }
    if (tr_popover != 0) tr_popover = 0;
}

void terra_render_shell(const terra_ctx_t *ctx) {
    if (!ctx) return;
    pending_action = TERRA_ACT_NONE;
    render_top_bar(ctx);
    if (ctx->show_desktop) render_clock_widget(ctx);
}

void terra_render_popover(const terra_ctx_t *ctx) {
    if (!ctx) return;
    i32 bh = terra_bar_h();
    if (tr_popover == 1) draw_notification_panel((i32)gfx_width(), bh);
    else if (tr_popover == 2) draw_status_panel((i32)gfx_width(), bh);
    else if (tr_popover == 3) draw_weather_panel(bh);
}

void terra_render_dock(const terra_ctx_t *ctx) {
    if (!ctx) return;
    render_dock_impl(ctx);
}

void terra_render(const terra_ctx_t *ctx) {
    terra_render_shell(ctx);
    terra_render_dock(ctx);
    terra_render_popover(ctx);
}

i32 terra_take_action(void) {
    i32 a = pending_action;
    pending_action = TERRA_ACT_NONE;
    return a;
}
