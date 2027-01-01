// kernel/gui/gui.c: QNU Operating System graphical environment.
// Independent QNU design language:
//   Primary BG:   #101114   Secondary BG: #181A20   Elevated:  #20232B
//   Accent 1:     #A5B4FC   Accent 2:     #A78BFA
//   Text Main:    #F3F4F6   Text Muted:   #9296A3
#include <qnu/gui.h>
#include <qnu/gui_editor.h>
#include <qnu/gfx.h>
#include <qnu/console.h>
#include <qnu/rtc.h>
#include <qnu/pci.h>
#include <qnu/acpi.h>
#include <qnu/boot.h>
#include <qnu/boot_internal.h>
#include <limine.h>
#include <qnu/mm.h>
#include <qnu/cpu.h>
#include <qnu/shell.h>

/* ---- QNU Palette Constants ---- */
#define C_BG        0xFF101114u
#define C_BG_SEC    0xFF181A20u
#define C_ELEV      0xFF20232Bu
#define C_ELEV_HOV  0xFF282C36u
#define C_BORDER    0x1FFFFFFFu
#define C_BORDER_HI 0x44A5B4FCu
#define C_TEXT      0xFFF3F4F6u
#define C_MUTED     0xFF9296A3u
#define C_ACC_IND   0xFFA5B4FCu
#define C_ACC_VIO   0xFFA78BFAu
#define C_ACC_MONO  0xFFE5E7EBu
#define C_OK        0xFF6EE7B7u
#define C_WARN      0xFFFCD34Du
#define C_ERR       0xFFFCA5A5u

static u32 accent_color = C_ACC_IND;
static u32 accent_soft  = 0x26A5B4FCu;
static i32 accent_idx   = 0; /* 0=Indigo #A5B4FC, 1=Violet #A78BFA, 2=Mono #E5E7EB */

static void set_accent(i32 idx) {
    accent_idx = idx;
    if (idx == 1) { accent_color = C_ACC_VIO;  accent_soft = 0x26A78BFAu; }
    else if (idx == 2) { accent_color = C_ACC_MONO; accent_soft = 0x22E5E7EBu; }
    else { accent_color = C_ACC_IND; accent_soft = 0x26A5B4FCu; }
}

/* ---- View & Modal States ---- */
typedef enum {
    VIEW_WELCOME  = 0,
    VIEW_SETTINGS = 1,
    VIEW_DOCS     = 2,
    VIEW_TERMINAL = 3,
    VIEW_EDITOR   = 4
} ui_view_t;

typedef enum { POP_NONE = 0, POP_NET = 1, POP_BT = 2 } ui_popover_t;
typedef enum { MODAL_NONE = 0, MODAL_SHUTDOWN = 1, MODAL_RESTART = 2 } ui_modal_t;

typedef struct { i32 x, y, w, h; } rect_t;
static bool pt_in(rect_t r, i32 px, i32 py) {
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}
static i32 clamp_i32(i32 v, i32 lo, i32 hi) { return v < lo ? lo : (v > hi ? hi : v); }
static i32 step_toward(i32 cur, i32 target, i32 step) {
    if (cur < target) return (cur + step > target) ? target : cur + step;
    if (cur > target) return (cur - step < target) ? target : cur - step;
    return cur;
}

static void append_str(char *dst, i32 *pos, i32 cap, const char *s) {
    while (s && *s && *pos < cap - 1) dst[(*pos)++] = *s++;
    dst[*pos] = 0;
}
static void append_u64(char *dst, i32 *pos, i32 cap, u64 v) {
    char tmp[24]; i32 n = 0;
    if (v == 0) tmp[n++] = '0';
    else while (v > 0 && n < 22) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n > 0 && *pos < cap - 1) dst[(*pos)++] = tmp[--n];
    dst[*pos] = 0;
}
static void append_2d(char *dst, i32 *pos, i32 cap, u32 v) {
    if (*pos < cap - 1) dst[(*pos)++] = (char)('0' + ((v / 10) % 10));
    if (*pos < cap - 1) dst[(*pos)++] = (char)('0' + (v % 10));
    dst[*pos] = 0;
}
static bool str_starts(const char *s, const char *p) {
    while (*p) if (*s++ != *p++) return false;
    return true;
}
static bool str_contains_ci(const char *s, const char *q) {
    if (!q || !*q) return true;
    for (; *s; s++) {
        const char *a = s, *b = q;
        while (*a && *b) {
            char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
            char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
            if (ca != cb) break;
            a++; b++;
        }
        if (!*b) return true;
    }
    return false;
}
static bool str_contains(const char *s, const char *n) {
    for (; *s; s++) {
        const char *a = s, *b = n;
        while (*a && *b && *a == *b) { a++; b++; }
        if (!*b) return true;
    }
    return false;
}

/* ---- State ---- */
static bool active = false, open_requested = false;
static u32 sw = 0, sh = 0;
static const i32 PANEL_H = 34;

static ui_view_t view = VIEW_WELCOME;
static i32 view_anim = 1000;
static i32 enter_anim = 0;
static i32 card_hover[4] = {0, 0, 0, 0};

static bool launcher_open = false;
static char launcher_q[32];
static i32 launcher_q_len = 0;
static i32 launcher_sel = 0;

static ui_popover_t popover = POP_NONE;
static ui_modal_t modal = MODAL_NONE;

static gui_lang_t lang = LANG_EN;
static bool wallpaper_dirty = true;
static i32 brightness = 100;
static bool animations_on = true;
static bool clock_24h = true;

/* Settings (10 unified sections) */
static i32 set_tab = 0;
static i32 set_pill_y = 0;
static bool dragging_brightness = false;
static u32 kbd_test[48];
static i32 kbd_test_len = 0;

/* Documentation */
static u32 doc_idx = 0;
static i32 doc_scroll = 0, doc_scroll_target = 0;
static bool dragging_doc_sb = false;

/* Terminal (multi-tab UI + live qnu-shell scrollback) */
static i32 term_tabs = 1;
static i32 term_active_tab = 0;
static i32 term_scroll = 0;
static bool dragging_term_sb = false;
static bool term_selecting = false;
static i32 sel_r0 = -1, sel_c0 = -1, sel_r1 = -1, sel_c1 = -1;

/* Input */
static i32 mx = 0, my = 0, prev_mx = -1, prev_my = -1;
static u8 prev_btn = 0;
static bool left_down = false, left_pressed = false, left_released = false;
static u64 last_tick = 0;
static u32 last_con_ver = 0, last_sec = 0;
static bool needs_redraw = true;

/* Cached hit rects */
static rect_t r_p_launcher, r_p_date, r_p_net, r_p_bt, r_p_restart, r_p_power;
static rect_t r_cards[4];
static rect_t r_win_back;
static rect_t r_term_add_tab;
static rect_t r_term_tab[4];

/* ---- Settings Labels ---- */
static const char *SET_NAMES[10] = {
    "Appearance",
    "Display",
    "Sound",
    "Network",
    "Bluetooth",
    "Keyboard",
    "Mouse & Touchpad",
    "Power",
    "Language & Region",
    "About QNU",
};

/* ---- Launcher Catalog ---- */
typedef struct { const char *name; const char *cat; i32 kind; i32 arg; } launch_item_t;
static const launch_item_t LAUNCH_ITEMS[] = {
    { "Editor",            "Applications", 0, VIEW_EDITOR },
    { "Terminal",          "Applications", 0, VIEW_TERMINAL },
    { "Documentation",     "Applications", 0, VIEW_DOCS },
    { "Settings",          "Applications", 0, VIEW_SETTINGS },
    { "Appearance",        "Settings",     1, 0 },
    { "Display",           "Settings",     1, 1 },
    { "Sound",             "Settings",     1, 2 },
    { "Network",           "Settings",     1, 3 },
    { "Bluetooth",         "Settings",     1, 4 },
    { "Keyboard",          "Settings",     1, 5 },
    { "Mouse & Touchpad",  "Settings",     1, 6 },
    { "Power",             "Settings",     1, 7 },
    { "Language & Region", "Settings",     1, 8 },
    { "About QNU",         "Settings",     1, 9 },
    { "Restart",           "System",       2, 1 },
    { "Shut Down",         "System",       2, 0 },
};
#define LAUNCH_COUNT (i32)(sizeof(LAUNCH_ITEMS)/sizeof(LAUNCH_ITEMS[0]))

/* ---- Wallpaper (smooth #101114 with subtle QNU dot-grid & restrained glow) ---- */
static u32 blend_rgb(u32 dst, u32 src, u32 a) {
    if (a == 0) return dst;
    if (a >= 255) return src & 0x00FFFFFFu;
    u32 inv = 255u - a;
    u32 rb = (((src & 0x00FF00FFu) * a) + ((dst & 0x00FF00FFu) * inv) + 0x00800080u) >> 8;
    u32 g  = ((((src >> 8) & 0xFFu) * a) + (((dst >> 8) & 0xFFu) * inv) + 0x80u) >> 8;
    return (rb & 0x00FF00FFu) | ((g & 0xFFu) << 8);
}

static void rebuild_wallpaper(void) {
    gfx_fb_t *fb = gfx_get_fb();
    u32 *buf = gfx_get_back();
    if (!fb || !buf || sw == 0 || sh == 0) return;

    u32 stride = fb->pitch / 4;
    i32 ga_x = (i32)(sw * 50 / 100), ga_y = (i32)(sh * 18 / 100);
    i32 gb_x = (i32)(sw * 82 / 100), gb_y = (i32)(sh * 82 / 100);
    i64 gr = (i64)(sw * 46 / 100);
    i64 gr2 = gr * gr; if (gr2 < 1) gr2 = 1;
    u32 a1 = accent_color & 0x00FFFFFFu;
    u32 a2 = C_ACC_VIO & 0x00FFFFFFu;

    for (u32 y = 0; y < sh; y++) {
        u32 base = 0x101114u;
        i64 dya = (i64)y - ga_y, dyb = (i64)y - gb_y;
        i64 dya2 = dya * dya, dyb2 = dyb * dyb;
        u32 *row = buf + (y * stride);
        bool dot_y = (y >= 48) && ((y % 48) == 0);
        for (u32 x = 0; x < sw; x++) {
            u32 col = base;
            i64 dxa = (i64)x - ga_x;
            i64 da2 = dxa * dxa + dya2;
            if (da2 < gr2) {
                u32 f = (u32)(((gr2 - da2) * 255) / gr2);
                u32 a = (20u * f * f) / (255u * 255u);
                if (a > 0) col = blend_rgb(col, a1, a);
            }
            i64 dxb = (i64)x - gb_x;
            i64 db2 = dxb * dxb + dyb2;
            if (db2 < gr2) {
                u32 f = (u32)(((gr2 - db2) * 255) / gr2);
                u32 a = (14u * f * f) / (255u * 255u);
                if (a > 0) col = blend_rgb(col, a2, a);
            }
            if (dot_y && x >= 48 && ((x % 48) == 0)) {
                col = blend_rgb(col, 0xA5B4FCu, 22);
            }
            row[x] = col;
        }
    }
    gfx_save_wallpaper();
    wallpaper_dirty = false;
}

static rect_t get_win_rect(i32 anim_p) {
    i32 max_w = (i32)sw - 64; if (max_w > 1040) max_w = 1040;
    i32 max_h = (i32)sh - PANEL_H - 52; if (max_h > 660) max_h = 660;
    i32 inv = 1000 - anim_p;
    i32 ease = 1000 - (inv * inv) / 1000;
    i32 w = max_w - ((max_w * 4 * (1000 - ease)) / 100000);
    i32 h = max_h - ((max_h * 4 * (1000 - ease)) / 100000);
    i32 x = ((i32)sw - w) / 2;
    i32 y = PANEL_H + ((i32)sh - PANEL_H - h) / 2 + (16 * (1000 - ease)) / 1000;
    return (rect_t){ x, y, w, h };
}

static void switch_view(ui_view_t next) {
    if (next == view) return;
    view = next;
    launcher_open = false;
    popover = POP_NONE;
    modal = MODAL_NONE;
    view_anim = animations_on ? 0 : 1000;
    if (next == VIEW_TERMINAL) { term_scroll = 0; term_selecting = false; }
    needs_redraw = true;
}

static void run_launch_item(const launch_item_t *it) {
    launcher_open = false;
    launcher_q_len = 0;
    launcher_q[0] = 0;
    if (it->kind == 0) switch_view((ui_view_t)it->arg);
    else if (it->kind == 1) { set_tab = it->arg; switch_view(VIEW_SETTINGS); }
    else if (it->kind == 2) modal = it->arg ? MODAL_RESTART : MODAL_SHUTDOWN;
    needs_redraw = true;
}

/* ---- Top Compact System Panel ---- */
static void format_clock(char *out, i32 cap) {
    static const char *MONTHS[12] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
    rtc_time_t rt; rtc_get_display_time(&rt);
    i32 p = 0;
    append_str(out, &p, cap, MONTHS[(rt.month >= 1 && rt.month <= 12) ? (u32)(rt.month - 1) : 0]);
    append_str(out, &p, cap, " ");
    append_u64(out, &p, cap, rt.day);
    append_str(out, &p, cap, "  ");
    if (clock_24h) { append_2d(out, &p, cap, rt.hour); append_str(out, &p, cap, ":"); append_2d(out, &p, cap, rt.minute); }
    else {
        u32 h12 = rt.hour % 12; if (h12 == 0) h12 = 12;
        append_2d(out, &p, cap, h12); append_str(out, &p, cap, ":"); append_2d(out, &p, cap, rt.minute);
        append_str(out, &p, cap, rt.hour >= 12 ? " PM" : " AM");
    }
}

static void draw_panel(void) {
    gfx_fill_rect_alpha(0, 0, (i32)sw, PANEL_H, 0xE6101114u);
    gfx_fill_rect_alpha(0, PANEL_H - 1, (i32)sw, 1, C_BORDER);

    // Left: QNU Launcher pill
    r_p_launcher = (rect_t){ 10, 5, 70, PANEL_H - 10 };
    bool lhov = pt_in(r_p_launcher, mx, my) || launcher_open;
    gfx_fill_rounded_rect(r_p_launcher.x, r_p_launcher.y, r_p_launcher.w, r_p_launcher.h, 6,
                          lhov ? accent_soft : C_ELEV);
    if (lhov) gfx_stroke_rounded_rect(r_p_launcher.x, r_p_launcher.y, r_p_launcher.w, r_p_launcher.h, 6, C_BORDER_HI);
    gfx_fill_circle(r_p_launcher.x + 14, r_p_launcher.y + 12, 4, accent_color);
    gui_draw_text(r_p_launcher.x + 26, r_p_launcher.y + 4, "QNU", C_TEXT, 1);

    // Workspace dots
    gfx_fill_rounded_rect(90, 8, 44, PANEL_H - 16, 6, C_BG_SEC);
    gfx_fill_rounded_rect(94, 12, 16, 10, 3, view == VIEW_WELCOME ? accent_color : C_ELEV);
    gfx_fill_rounded_rect(114, 12, 16, 10, 3, view != VIEW_WELCOME ? accent_color : C_ELEV);

    // Active app indicator
    const char *app_name = (view == VIEW_SETTINGS) ? "Settings" :
                           (view == VIEW_DOCS) ? "Documentation" :
                           (view == VIEW_TERMINAL) ? "Terminal" :
                           (view == VIEW_EDITOR) ? "Editor" : "Home";
    gui_draw_text(146, 9, app_name, C_MUTED, 1);

    // Right: Clock, Network, Bluetooth, Restart, Power
    i32 rx = (i32)sw - 10;
    r_p_power   = (rect_t){ rx - 28, 5, 28, PANEL_H - 10 }; rx -= 32;
    r_p_restart = (rect_t){ rx - 28, 5, 28, PANEL_H - 10 }; rx -= 36;
    r_p_bt      = (rect_t){ rx - 28, 5, 28, PANEL_H - 10 }; rx -= 32;
    r_p_net     = (rect_t){ rx - 30, 5, 30, PANEL_H - 10 }; rx -= 38;

    char cbuf[32]; format_clock(cbuf, 32);
    i32 cw = gui_text_width(cbuf, 1) + 16;
    r_p_date = (rect_t){ rx - cw, 5, cw, PANEL_H - 10 };
    if (pt_in(r_p_date, mx, my)) gfx_fill_rounded_rect(r_p_date.x, r_p_date.y, r_p_date.w, r_p_date.h, 6, C_ELEV);
    gui_draw_text(r_p_date.x + 8, r_p_date.y + 4, cbuf, C_TEXT, 1);

    bool eth = pci_has_ethernet(), wifi = pci_has_wifi(), bt = pci_has_bluetooth();
    if (pt_in(r_p_net, mx, my) || popover == POP_NET) gfx_fill_rounded_rect(r_p_net.x, r_p_net.y, r_p_net.w, r_p_net.h, 6, C_ELEV);
    if (wifi || !eth) gui_draw_icon_wifi(r_p_net.x + 15, r_p_net.y + 13, wifi, C_TEXT);
    else gui_draw_icon_ethernet(r_p_net.x + 15, r_p_net.y + 12, true, C_TEXT);

    if (pt_in(r_p_bt, mx, my) || popover == POP_BT) gfx_fill_rounded_rect(r_p_bt.x, r_p_bt.y, r_p_bt.w, r_p_bt.h, 6, C_ELEV);
    gui_draw_icon_bluetooth(r_p_bt.x + 14, r_p_bt.y + 12, bt, C_TEXT);

    if (pt_in(r_p_restart, mx, my)) gfx_fill_rounded_rect(r_p_restart.x, r_p_restart.y, r_p_restart.w, r_p_restart.h, 6, 0x26FCD34Du);
    gui_draw_icon_restart(r_p_restart.x + 14, r_p_restart.y + 12, pt_in(r_p_restart, mx, my) ? C_WARN : C_MUTED);

    if (pt_in(r_p_power, mx, my)) gfx_fill_rounded_rect(r_p_power.x, r_p_power.y, r_p_power.w, r_p_power.h, 6, 0x26FCA5A5u);
    gui_draw_icon_power(r_p_power.x + 14, r_p_power.y + 12, pt_in(r_p_power, mx, my) ? C_ERR : C_MUTED);
}

/* ---- Welcome Screen ---- */
static void draw_welcome(void) {
    i32 cx = (i32)sw / 2;
    i32 slide = (1000 - enter_anim) * 18 / 1000;
    i32 top_y = (i32)(sh * 22 / 100) + slide;

    gui_draw_qnu_logo(cx, top_y, 28, accent_color, C_BG);
    gui_draw_text_center(cx, top_y + 46, "Welcome to QNU.", C_TEXT, 2);
    gui_draw_text_center(cx, top_y + 84, "A different foundation. A new computing experience.", C_MUTED, 1);

    // 4 destinations: Settings, Documentation, Terminal, Editor
    i32 gap = 18;
    i32 cw = ((i32)sw - 80 - gap * 3) / 4;
    if (cw > 232) cw = 232;
    if (cw < 148) cw = 148;
    i32 ch = 156;
    i32 sx = cx - (cw * 4 + gap * 3) / 2;
    i32 by = top_y + 138;

    const char *titles[4] = { "Settings", "Documentation", "Terminal", "Editor" };
    const char *descs[4]  = { "System & prefs", "Manual & arch", "Native shell", "Code & files" };

    for (i32 i = 0; i < 4; i++) {
        i32 lift = (card_hover[i] * 5) / 1000;
        i32 x = sx + i * (cw + gap);
        i32 y = by - lift;
        r_cards[i] = (rect_t){ x, by, cw, ch };

        gfx_fill_rounded_rect(x, y, cw, ch, 14, card_hover[i] > 150 ? C_ELEV : C_BG_SEC);
        gfx_stroke_rounded_rect(x, y, cw, ch, 14, card_hover[i] > 150 ? C_BORDER_HI : C_BORDER);

        // Top-right keycap badge
        char kn[2] = { (char)('1' + i), 0 };
        gfx_fill_rounded_rect(x + cw - 30, y + 12, 18, 18, 4, C_ELEV);
        gui_draw_text_center(x + cw - 21, y + 13, kn, C_MUTED, 1);

        // Minimal icon tile
        i32 ix = x + 20, iy = y + 20;
        if (i == 0) gui_draw_icon_settings(ix, iy, 44);
        else if (i == 1) gui_draw_icon_docs(ix, iy, 44);
        else if (i == 2) gui_draw_icon_terminal(ix, iy, 44);
        else gui_draw_icon_editor(ix, iy, 44);

        gui_draw_text(x + 20, y + 86, titles[i], C_TEXT, 1);
        gui_draw_text(x + 20, y + 108, descs[i], C_MUTED, 1);

        // Subtle accent underline on hover
        if (card_hover[i] > 150) {
            gfx_fill_rounded_rect(x + 20, y + ch - 14, 32, 2, 1, accent_color);
        }
    }

    // Minimalist bottom shortcut bar
    const char *hint = "Tab  Launcher     1-4  Destinations     Esc  Back";
    i32 hw = gui_text_width(hint, 1) + 28;
    gfx_fill_rounded_rect(cx - hw / 2, (i32)sh - 44, hw, 26, 8, C_BG_SEC);
    gfx_stroke_rounded_rect(cx - hw / 2, (i32)sh - 44, hw, 26, 8, C_BORDER);
    gui_draw_text_center(cx, (i32)sh - 39, hint, C_MUTED, 1);
}

/* ---- Shared Window '<' Back Button ---- */
static void draw_back_btn(rect_t win) {
    r_win_back = (rect_t){ win.x + 12, win.y + 8, 30, 26 };
    bool hov = pt_in(r_win_back, mx, my);
    gfx_fill_rounded_rect(r_win_back.x, r_win_back.y, r_win_back.w, r_win_back.h, 6, hov ? accent_soft : C_ELEV);
    gui_draw_icon_back(r_win_back.x + 15, r_win_back.y + 13, hov ? accent_color : C_TEXT);
}

/* ---- Native QNU Terminal (minimal title bar, tabs, syntax highlight, mouse) ---- */
static u32 term_col(const char *l) {
    if (str_contains(l, "[FAIL]") || str_contains(l, "PANIC") || str_contains(l, "not found")) return C_ERR;
    if (str_contains(l, "[OK]") || str_starts(l, "qnu:")) return C_OK;
    if (str_contains(l, "[RUST]")) return C_WARN;
    if (str_contains(l, "[ZIG]")) return accent_color;
    if (str_contains(l, "[C]") || str_contains(l, "[ASM]")) return C_ACC_VIO;
    return C_TEXT;
}

static void draw_terminal(rect_t win) {
    i32 hh = 42;
    gfx_fill_rounded_rect(win.x, win.y, win.w, win.h, 12, C_BG);
    gfx_fill_rounded_rect(win.x, win.y, win.w, hh, 12, C_BG_SEC);
    gfx_fill_rect_alpha(win.x, win.y + hh - 12, win.w, 12, C_BG_SEC);
    gfx_fill_rect_alpha(win.x, win.y + hh - 1, win.w, 1, C_BORDER);
    gfx_stroke_rounded_rect(win.x, win.y, win.w, win.h, 12, C_BORDER);

    draw_back_btn(win);

    // Tabs bar
    i32 tx = win.x + 52;
    for (i32 i = 0; i < term_tabs; i++) {
        r_term_tab[i] = (rect_t){ tx, win.y + 8, 92, 26 };
        bool act = (i == term_active_tab);
        gfx_fill_rounded_rect(tx, win.y + 8, 92, 26, 6, act ? C_ELEV : C_BG_SEC);
        if (act) gfx_fill_rounded_rect(tx + 12, win.y + 32, 68, 2, 1, accent_color);
        char lbl[16]; i32 lp = 0;
        append_str(lbl, &lp, 16, "shell ");
        append_u64(lbl, &lp, 16, (u64)(i + 1));
        gui_draw_text_center(tx + 46, win.y + 13, lbl, act ? C_TEXT : C_MUTED, 1);
        tx += 98;
    }
    if (term_tabs < 4) {
        r_term_add_tab = (rect_t){ tx, win.y + 8, 26, 26 };
        gfx_fill_rounded_rect(tx, win.y + 8, 26, 26, 6, pt_in(r_term_add_tab, mx, my) ? C_ELEV_HOV : C_ELEV);
        gui_draw_text_center(tx + 13, win.y + 13, "+", C_MUTED, 1);
    } else {
        r_term_add_tab = (rect_t){ 0, 0, 0, 0 };
    }

    // Active layout badge top-right
    const char *kc = kbd_layout_code(kbd_get_layout());
    gfx_fill_rounded_rect(win.x + win.w - 52, win.y + 9, 40, 24, 5, C_ELEV);
    gui_draw_text_center(win.x + win.w - 32, win.y + 13, kc, C_MUTED, 1);

    // Content area
    i32 px = win.x + 16, py = win.y + hh + 12;
    i32 tw = win.w - 44, th = win.h - hh - 24;
    i32 vr = th / 16; if (vr < 1) vr = 1;
    i32 vc = tw / 8;  if (vc < 1) vc = 1;

    u32 total = console_buf_line_count();
    i32 max_s = (i32)total - vr; if (max_s < 0) max_s = 0;
    term_scroll = clamp_i32(term_scroll, 0, max_s);
    i32 first = max_s - term_scroll;

    i32 nr0 = sel_r0, nc0 = sel_c0, nr1 = sel_r1, nc1 = sel_c1;
    if (nr0 > nr1 || (nr0 == nr1 && nc0 > nc1)) { i32 t = nr0; nr0 = nr1; nr1 = t; t = nc0; nc0 = nc1; nc1 = t; }

    rect_t text_r = { px, py, tw, vr * 16 };
    rect_t sb_r = { win.x + win.w - 14, py, 6, th };
    if (left_pressed && pt_in(sb_r, mx, my)) dragging_term_sb = true;
    if (left_released) { dragging_term_sb = false; term_selecting = false; }
    if (dragging_term_sb && max_s > 0) {
        term_scroll = max_s - (clamp_i32(my - sb_r.y, 0, sb_r.h) * max_s) / sb_r.h;
        first = max_s - term_scroll;
    } else if (left_pressed && pt_in(text_r, mx, my)) {
        term_selecting = true;
        sel_r0 = first + (my - py) / 16; sel_c0 = (mx - px) / 8;
        sel_r1 = sel_r0; sel_c1 = sel_c0;
    } else if (term_selecting && left_down) {
        sel_r1 = first + clamp_i32((my - py) / 16, 0, vr - 1);
        sel_c1 = clamp_i32((mx - px) / 8, 0, vc);
    }

    for (i32 r = 0; r < vr; r++) {
        i32 idx = first + r;
        if (idx >= (i32)total) break;
        const char *ln = console_buf_get_line((u32)idx);
        i32 ly = py + r * 16;
        if (nr0 >= 0 && idx >= nr0 && idx <= nr1 && !(nr0 == nr1 && nc0 == nc1)) {
            i32 sc = clamp_i32(idx == nr0 ? nc0 : 0, 0, vc);
            i32 ec = clamp_i32(idx == nr1 ? nc1 : vc, 0, vc);
            if (ec > sc) gfx_fill_rect_alpha(px + sc * 8, ly, (ec - sc) * 8, 16, accent_soft);
        }
        u32 col = term_col(ln);
        for (i32 c = 0; c < vc && ln[c]; c++)
            if (ln[c] != ' ') gui_draw_char_cp(px + c * 8, ly, (u32)(u8)ln[c], col, 1);
        if (idx == (i32)total - 1 && ((pit_get_ticks() / 35) % 2 == 0)) {
            i32 cc = (i32)console_buf_get_cursor_col();
            if (cc < vc) gfx_fill_rect_alpha(px + cc * 8, ly + 1, 7, 14, accent_color);
        }
    }
    gfx_fill_rounded_rect(sb_r.x, sb_r.y, sb_r.w, sb_r.h, 3, C_BG_SEC);
    if (max_s > 0) {
        i32 thm = (sb_r.h * vr) / (i32)total; if (thm < 24) thm = 24;
        i32 thy = sb_r.y + ((sb_r.h - thm) * (max_s - term_scroll)) / max_s;
        gfx_fill_rounded_rect(sb_r.x, thy, sb_r.w, thm, 3, accent_color);
    }
}

/* ---- Documentation Viewer ---- */
static void draw_docs(rect_t win) {
    i32 sb_w = 224;
    gfx_fill_rounded_rect(win.x, win.y, win.w, win.h, 12, C_BG_SEC);
    gfx_fill_rounded_rect(win.x, win.y, sb_w, win.h, 12, C_BG);
    gfx_fill_rect_alpha(win.x + sb_w - 12, win.y, 12, win.h, C_BG);
    gfx_fill_rect_alpha(win.x + sb_w - 1, win.y, 1, win.h, C_BORDER);
    gfx_stroke_rounded_rect(win.x, win.y, win.w, win.h, 12, C_BORDER);

    draw_back_btn(win);
    gui_draw_text(win.x + 52, win.y + 13, "Documentation", C_TEXT, 1);

    u32 cnt = gui_docs_count();
    i32 iy = win.y + 54;
    for (u32 i = 0; i < cnt; i++) {
        const doc_chapter_t *ch = gui_docs_get(i);
        rect_t row = { win.x + 10, iy, sb_w - 20, 40 };
        bool sel = (i == doc_idx), hov = pt_in(row, mx, my);
        if (left_pressed && hov) { doc_idx = i; doc_scroll = 0; doc_scroll_target = 0; needs_redraw = true; }
        if (sel) gfx_fill_rounded_rect(row.x, row.y, row.w, row.h, 8, accent_soft);
        else if (hov) gfx_fill_rounded_rect(row.x, row.y, row.w, row.h, 8, C_ELEV);
        gui_draw_text(row.x + 12, row.y + 5, ch->title, sel ? accent_color : C_TEXT, 1);
        gui_draw_text(row.x + 12, row.y + 21, ch->category, C_MUTED, 1);
        iy += 44;
    }

    const doc_chapter_t *doc = gui_docs_get(doc_idx);
    i32 px = win.x + sb_w + 30, py = win.y + 28;
    i32 pw = win.w - sb_w - 60, ph = win.h - 56;
    i32 lh = 22, vl = ph / lh;
    i32 max_s = (i32)doc->line_count - vl; if (max_s < 0) max_s = 0;
    doc_scroll_target = clamp_i32(doc_scroll_target, 0, max_s * lh);

    rect_t bar = { win.x + win.w - 14, py, 6, ph };
    if (left_pressed && pt_in(bar, mx, my)) dragging_doc_sb = true;
    if (left_released) dragging_doc_sb = false;
    if (dragging_doc_sb && max_s > 0) {
        doc_scroll_target = (clamp_i32(my - bar.y, 0, bar.h) * max_s * lh) / bar.h;
        doc_scroll = doc_scroll_target;
    }

    for (u32 i = 0; i < doc->line_count; i++) {
        i32 ly = py + (i32)i * lh - doc_scroll;
        if (ly < py - 12 || ly + 16 > win.y + win.h - 20) continue;
        const char *ln = doc->lines[i];
        if (!ln || !ln[0]) continue;
        if (str_starts(ln, "# ")) {
            gui_draw_text(px, ly - 2, ln + 2, C_TEXT, 1);
            gfx_fill_rect_alpha(px, ly + 16, pw, 1, C_BORDER);
        } else if (str_starts(ln, "## ")) {
            gui_draw_text(px, ly, ln + 3, accent_color, 1);
        } else if (str_starts(ln, "$ ")) {
            gfx_fill_rounded_rect(px, ly - 2, pw - 8, 20, 5, C_BG);
            gui_draw_text(px + 10, ly, "$", C_OK, 1);
            gui_draw_text(px + 26, ly, ln + 2, C_TEXT, 1);
        } else if (str_starts(ln, "> ")) {
            gfx_fill_rounded_rect(px, ly - 2, pw - 8, 20, 5, accent_soft);
            gfx_fill_rect_alpha(px, ly - 2, 2, 20, accent_color);
            gui_draw_text(px + 12, ly, ln + 2, C_TEXT, 1);
        } else if (str_starts(ln, "- ")) {
            gfx_fill_circle(px + 5, ly + 8, 2, accent_color);
            gui_draw_text(px + 16, ly, ln + 2, C_MUTED, 1);
        } else {
            gui_draw_text(px, ly, ln, C_MUTED, 1);
        }
    }
    if (max_s > 0) {
        gfx_fill_rounded_rect(bar.x, bar.y, bar.w, bar.h, 3, C_BG);
        i32 thm = (bar.h * vl) / (i32)doc->line_count; if (thm < 24) thm = 24;
        i32 thy = bar.y + ((bar.h - thm) * doc_scroll) / (max_s * lh);
        gfx_fill_rounded_rect(bar.x, thy, bar.w, thm, 3, accent_color);
    }
}

/* ---- Unified QNU Settings (10 sections) ---- */
static void draw_kv_row(i32 x, i32 y, i32 w, const char *k, const char *v) {
    gfx_fill_rounded_rect(x, y, w, 34, 7, C_ELEV);
    gui_draw_text(x + 14, y + 9, k, C_MUTED, 1);
    gui_draw_text(x + w - gui_text_width(v, 1) - 14, y + 9, v, C_TEXT, 1);
}

static void draw_settings(rect_t win) {
    i32 sb_w = 224;
    gfx_fill_rounded_rect(win.x, win.y, win.w, win.h, 12, C_BG_SEC);
    gfx_fill_rounded_rect(win.x, win.y, sb_w, win.h, 12, C_BG);
    gfx_fill_rect_alpha(win.x + sb_w - 12, win.y, 12, win.h, C_BG);
    gfx_fill_rect_alpha(win.x + sb_w - 1, win.y, 1, win.h, C_BORDER);
    gfx_stroke_rounded_rect(win.x, win.y, win.w, win.h, 12, C_BORDER);

    draw_back_btn(win);
    gui_draw_text(win.x + 52, win.y + 13, "Settings", C_TEXT, 1);

    i32 by = win.y + 52;
    i32 ty = by + set_tab * 36;
    if (set_pill_y == 0) set_pill_y = ty;
    gfx_fill_rounded_rect(win.x + 10, set_pill_y, sb_w - 20, 32, 7, accent_soft);
    gfx_fill_rounded_rect(win.x + 10, set_pill_y + 7, 2, 18, 1, accent_color);

    for (i32 i = 0; i < 10; i++) {
        rect_t r = { win.x + 10, by + i * 36, sb_w - 20, 32 };
        bool hov = pt_in(r, mx, my);
        if (left_pressed && hov) { set_tab = i; needs_redraw = true; }
        if (hov && i != set_tab) gfx_fill_rounded_rect(r.x, r.y, r.w, r.h, 7, C_ELEV);
        gui_draw_text(r.x + 14, r.y + 8, SET_NAMES[i], i == set_tab ? accent_color : C_MUTED, 1);
    }

    i32 px = win.x + sb_w + 30, py = win.y + 28, pw = win.w - sb_w - 60;
    gui_draw_text(px, py, SET_NAMES[set_tab], C_TEXT, 2);
    py += 44;

    if (set_tab == 0) {
        gui_draw_text(px, py, "Accent Color", C_MUTED, 1); py += 24;
        const char *an[3] = { "Indigo #A5B4FC", "Violet #A78BFA", "Monochrome" };
        u32 ac[3] = { C_ACC_IND, C_ACC_VIO, C_ACC_MONO };
        i32 bw = (pw - 24) / 3;
        for (i32 i = 0; i < 3; i++) {
            rect_t c = { px + i * (bw + 12), py, bw, 68 };
            if (left_pressed && pt_in(c, mx, my)) { set_accent(i); wallpaper_dirty = true; needs_redraw = true; }
            gfx_fill_rounded_rect(c.x, c.y, c.w, c.h, 10, C_ELEV);
            gfx_stroke_rounded_rect(c.x, c.y, c.w, c.h, 10, accent_idx == i ? ac[i] : C_BORDER);
            gfx_fill_circle(c.x + c.w / 2, c.y + 24, 10, ac[i]);
            gui_draw_text_center(c.x + c.w / 2, c.y + 44, an[i], C_TEXT, 1);
        }
        py += 88;
        draw_kv_row(px, py, pw, "Primary Background", "#101114"); py += 42;
        draw_kv_row(px, py, pw, "Secondary Surface", "#181A20"); py += 42;
        draw_kv_row(px, py, pw, "Elevated Surface", "#20232B");
    } else if (set_tab == 1) {
        char bbuf[16]; i32 bp = 0; append_u64(bbuf, &bp, 16, (u64)brightness); append_str(bbuf, &bp, 16, "%");
        gui_draw_text(px, py, "Brightness", C_TEXT, 1);
        gui_draw_text(px + pw - gui_text_width(bbuf, 1), py, bbuf, accent_color, 1); py += 26;
        rect_t tr = { px, py, pw, 8 };
        if (left_pressed && pt_in((rect_t){ tr.x - 4, tr.y - 10, tr.w + 8, 28 }, mx, my)) dragging_brightness = true;
        if (left_released) dragging_brightness = false;
        if (dragging_brightness) { brightness = 40 + (clamp_i32(mx - tr.x, 0, tr.w) * 60) / tr.w; needs_redraw = true; }
        gfx_fill_rounded_rect(tr.x, tr.y, tr.w, tr.h, 4, C_ELEV);
        i32 fw = (tr.w * (brightness - 40)) / 60;
        if (fw > 4) gfx_fill_rounded_rect(tr.x, tr.y, fw, tr.h, 4, accent_color);
        gfx_fill_circle(tr.x + fw, tr.y + 4, 8, C_TEXT);
        py += 34;

        rect_t tog = { px, py, pw, 40 };
        if (left_pressed && pt_in(tog, mx, my)) { animations_on = !animations_on; needs_redraw = true; }
        gfx_fill_rounded_rect(tog.x, tog.y, tog.w, tog.h, 8, C_ELEV);
        gui_draw_text(tog.x + 14, tog.y + 12, "Smooth Animations", C_TEXT, 1);
        gfx_fill_rounded_rect(tog.x + tog.w - 54, tog.y + 9, 40, 22, 11, animations_on ? accent_color : C_BG);
        gfx_fill_circle(animations_on ? tog.x + tog.w - 25 : tog.x + tog.w - 43, tog.y + 20, 8, C_BG);
        py += 54;

        char rbuf[48]; i32 rp = 0;
        append_u64(rbuf, &rp, 48, sw); append_str(rbuf, &rp, 48, " x "); append_u64(rbuf, &rp, 48, sh);
        append_str(rbuf, &rp, 48, "  (32 bpp ARGB)");
        draw_kv_row(px, py, pw, "Framebuffer", rbuf);
    } else if (set_tab == 2) {
        draw_kv_row(px, py, pw, "Audio Driver", "Not present (no HDA/AC97 driver)"); py += 44;
        draw_kv_row(px, py, pw, "Output Device", "Unavailable"); py += 44;
        gui_draw_text(px, py, "Audio support will appear here once implemented.", C_MUTED, 1);
    } else if (set_tab == 3) {
        draw_kv_row(px, py, pw, "Ethernet (PCI 02:00)", pci_has_ethernet() ? "Detected" : "Not detected"); py += 44;
        draw_kv_row(px, py, pw, "Wi-Fi (PCI 02:80)", pci_has_wifi() ? "Detected" : "Not detected");
    } else if (set_tab == 4) {
        draw_kv_row(px, py, pw, "HCI Controller (PCI 0D:11)", pci_has_bluetooth() ? "Detected" : "Not detected");
    } else if (set_tab == 5) {
        u32 lcnt = kbd_layout_count(), cur = kbd_get_layout();
        i32 col_w = (pw - 12) / 2;
        for (u32 i = 0; i < lcnt; i++) {
            rect_t b = { px + (i % 2) * (col_w + 12), py + (i / 2) * 42, col_w, 34 };
            bool sel = (i == cur);
            if (left_pressed && pt_in(b, mx, my)) { kbd_set_layout(i); needs_redraw = true; }
            gfx_fill_rounded_rect(b.x, b.y, b.w, b.h, 7, sel ? accent_soft : C_ELEV);
            if (sel) gfx_stroke_rounded_rect(b.x, b.y, b.w, b.h, 7, accent_color);
            gui_draw_text(b.x + 12, b.y + 9, kbd_layout_label(i), sel ? accent_color : C_TEXT, 1);
        }
        i32 ty = py + ((i32)(lcnt + 1) / 2) * 42 + 16;
        gui_draw_text(px, ty, "Test typing:", C_MUTED, 1);
        rect_t box = { px, ty + 22, pw, 40 };
        gfx_fill_rounded_rect(box.x, box.y, box.w, box.h, 8, C_BG);
        gfx_stroke_rounded_rect(box.x, box.y, box.w, box.h, 8, accent_color);
        if (kbd_test_len == 0) gui_draw_text(box.x + 12, box.y + 12, "Type here to test active layout...", C_MUTED, 1);
        else gui_draw_codepoint_buf(box.x + 12, box.y + 12, kbd_test, kbd_test_len, C_TEXT, 1);
    } else if (set_tab == 6) {
        char mb[32]; i32 mp = 0; append_u64(mb, &mp, 32, (u64)(mx < 0 ? 0 : mx)); append_str(mb, &mp, 32, ", "); append_u64(mb, &mp, 32, (u64)(my < 0 ? 0 : my));
        draw_kv_row(px, py, pw, "Pointer Position", mb); py += 44;
        draw_kv_row(px, py, pw, "Driver", "PS/2 Mouse (IRQ12, 100 Hz)"); py += 44;
        draw_kv_row(px, py, pw, "Left Button", left_down ? "Pressed" : "Released");
    } else if (set_tab == 7) {
        gui_draw_text(px, py, "Trigger immediate ACPI power transitions.", C_MUTED, 1); py += 30;
        rect_t br = { px, py, 160, 40 }, bp = { px + 174, py, 160, 40 };
        if (left_pressed && pt_in(br, mx, my)) { modal = MODAL_RESTART; needs_redraw = true; }
        if (left_pressed && pt_in(bp, mx, my)) { modal = MODAL_SHUTDOWN; needs_redraw = true; }
        gfx_fill_rounded_rect(br.x, br.y, br.w, br.h, 8, C_ELEV);
        gfx_stroke_rounded_rect(br.x, br.y, br.w, br.h, 8, C_BORDER);
        gui_draw_text_center(br.x + 80, br.y + 12, "Restart", C_WARN, 1);
        gfx_fill_rounded_rect(bp.x, bp.y, bp.w, bp.h, 8, C_ELEV);
        gfx_stroke_rounded_rect(bp.x, bp.y, bp.w, bp.h, 8, C_BORDER);
        gui_draw_text_center(bp.x + 80, bp.y + 12, "Shut Down", C_ERR, 1);
    } else if (set_tab == 8) {
        i32 lw = (pw - 24) / 5;
        for (i32 i = 0; i < LANG_COUNT; i++) {
            const gui_strings_t *ls = gui_i18n_get((gui_lang_t)i);
            rect_t b = { px + i * (lw + 6), py, lw, 34 };
            bool sel = ((i32)lang == i);
            if (left_pressed && pt_in(b, mx, my)) { lang = (gui_lang_t)i; needs_redraw = true; }
            gfx_fill_rounded_rect(b.x, b.y, b.w, b.h, 7, sel ? accent_soft : C_ELEV);
            gui_draw_text_center(b.x + b.w / 2, b.y + 9, ls->code, sel ? accent_color : C_TEXT, 1);
        }
        py += 50;
        rtc_time_t rt; rtc_get_display_time(&rt);
        char cs[24]; i32 cp = 0;
        append_2d(cs, &cp, 24, rt.hour); append_str(cs, &cp, 24, ":"); append_2d(cs, &cp, 24, rt.minute); append_str(cs, &cp, 24, ":"); append_2d(cs, &cp, 24, rt.second);
        draw_kv_row(px, py, pw, "Current Time", cs); py += 42;

        i32 tz = rtc_get_tz_offset();
        char tzs[20]; i32 tp = 0; append_str(tzs, &tp, 20, "UTC");
        if (tz >= 0) append_str(tzs, &tp, 20, "+"); else { append_str(tzs, &tp, 20, "-"); tz = -tz; }
        append_u64(tzs, &tp, 20, (u64)(tz / 60));
        gfx_fill_rounded_rect(px, py, pw, 36, 7, C_ELEV);
        gui_draw_text(px + 14, py + 10, "Timezone", C_MUTED, 1);
        rect_t bm = { px + pw - 140, py + 4, 30, 28 }, bp2 = { px + pw - 42, py + 4, 30, 28 };
        if (left_pressed && pt_in(bm, mx, my)) { rtc_set_tz_offset(rtc_get_tz_offset() - 60); needs_redraw = true; }
        if (left_pressed && pt_in(bp2, mx, my)) { rtc_set_tz_offset(rtc_get_tz_offset() + 60); needs_redraw = true; }
        gfx_fill_rounded_rect(bm.x, bm.y, bm.w, bm.h, 5, C_BG_SEC);
        gfx_fill_rounded_rect(bp2.x, bp2.y, bp2.w, bp2.h, 5, C_BG_SEC);
        gui_draw_text_center(bm.x + 15, bm.y + 6, "-", C_TEXT, 1);
        gui_draw_text_center(bp2.x + 15, bp2.y + 6, "+", C_TEXT, 1);
        gui_draw_text_center(px + pw - 76, py + 10, tzs, accent_color, 1);
        py += 44;

        rect_t fr = { px, py, pw, 36 };
        if (left_pressed && pt_in(fr, mx, my)) { clock_24h = !clock_24h; needs_redraw = true; }
        gfx_fill_rounded_rect(fr.x, fr.y, fr.w, fr.h, 7, C_ELEV);
        gui_draw_text(fr.x + 14, fr.y + 10, "Clock Format", C_MUTED, 1);
        const char *fl = clock_24h ? "24-hour" : "12-hour";
        gui_draw_text(fr.x + fr.w - gui_text_width(fl, 1) - 14, fr.y + 10, fl, accent_color, 1);
    } else {
        const struct qnu_boot_info *bi = boot_info_get();
        u64 ram_b = 0; struct limine_memmap_response *mm = boot_memmap();
        if (mm) for (u64 i = 0; i < mm->entry_count; i++) {
            struct limine_memmap_entry *e = mm->entries[i];
            if (e->type == LIMINE_MEMMAP_USABLE || e->type == LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE ||
                e->type == LIMINE_MEMMAP_KERNEL_AND_MODULES || e->type == LIMINE_MEMMAP_ACPI_RECLAIMABLE)
                ram_b += e->length;
        }
        if (ram_b == 0) ram_b = bi->usable_memory;
        char mb[64], pb[24], ub[32], cb[48];
        i32 p1 = 0, p2 = 0, p3 = 0, p4 = 0;
        append_u64(mb, &p1, 64, bi->usable_memory / 1024 / 1024); append_str(mb, &p1, 64, " MB usable / ");
        append_u64(mb, &p1, 64, ram_b / 1024 / 1024); append_str(mb, &p1, 64, " MB RAM");
        append_u64(pb, &p2, 24, (u64)pci_dev_count()); append_str(pb, &p2, 24, " devices");
        u64 sec = pit_get_ticks() / 100;
        append_u64(ub, &p3, 32, sec / 60); append_str(ub, &p3, 32, "m "); append_u64(ub, &p3, 32, sec % 60); append_str(ub, &p3, 32, "s");
        append_str(cb, &p4, 48, cpu_get_vendor()); append_str(cb, &p4, 48, cpu_has_apic() ? " (APIC)" : "");

        draw_kv_row(px, py, pw, "Operating System", "QNU Operating System"); py += 40;
        draw_kv_row(px, py, pw, "Version", "0.2 (MPL-2.0)"); py += 40;
        draw_kv_row(px, py, pw, "Architecture", "x86_64"); py += 40;
        draw_kv_row(px, py, pw, "Kernel", "Modular Monolithic (C11 / Rust / Zig)"); py += 40;
        draw_kv_row(px, py, pw, "Bootloader", "Limine (UEFI / BIOS)"); py += 40;
        draw_kv_row(px, py, pw, "Memory", mb); py += 40;
        draw_kv_row(px, py, pw, "Processor", cb); py += 40;
        draw_kv_row(px, py, pw, "PCI Devices", pb); py += 40;
        draw_kv_row(px, py, pw, "Uptime", ub);
    }
}

/* ---- Raycast / Linear-inspired Application Launcher ---- */
static void draw_launcher(void) {
    if (!launcher_open) return;
    gfx_fill_rect_alpha(0, 0, (i32)sw, (i32)sh, 0x88101114u);
    i32 lw = 520, lh = 380;
    i32 lx = ((i32)sw - lw) / 2, ly = (i32)(sh * 18 / 100);
    gfx_fill_rounded_rect(lx, ly, lw, lh, 14, C_BG_SEC);
    gfx_stroke_rounded_rect(lx, ly, lw, lh, 14, C_BORDER_HI);

    // Search input
    gfx_fill_rounded_rect(lx + 14, ly + 14, lw - 28, 38, 8, C_BG);
    if (launcher_q_len == 0) gui_draw_text(lx + 28, ly + 25, "Search apps, settings, or actions...", C_MUTED, 1);
    else gui_draw_text(lx + 28, ly + 25, launcher_q, C_TEXT, 1);
    gfx_fill_rect_alpha(lx, ly + 62, lw, 1, C_BORDER);

    // Filtered list
    i32 matched = 0, ry = ly + 72;
    for (i32 i = 0; i < LAUNCH_COUNT && matched < 8; i++) {
        const launch_item_t *it = &LAUNCH_ITEMS[i];
        if (!str_contains_ci(it->name, launcher_q) && !str_contains_ci(it->cat, launcher_q)) continue;
        rect_t r = { lx + 10, ry, lw - 20, 34 };
        bool hov = pt_in(r, mx, my);
        if (hov) launcher_sel = matched;
        if (left_pressed && hov) { run_launch_item(it); return; }
        bool sel = (matched == launcher_sel);
        if (sel) gfx_fill_rounded_rect(r.x, r.y, r.w, r.h, 7, accent_soft);
        gui_draw_text(r.x + 14, r.y + 9, it->name, sel ? accent_color : C_TEXT, 1);
        gui_draw_text(r.x + r.w - gui_text_width(it->cat, 1) - 14, r.y + 9, it->cat, C_MUTED, 1);
        ry += 36;
        matched++;
    }
    if (matched == 0) gui_draw_text_center(lx + lw / 2, ly + 120, "No matching items", C_MUTED, 1);
}

/* ---- Popovers & Power Modal ---- */
static void draw_popover(void) {
    if (popover == POP_NONE) return;
    i32 pw = 236, ph = popover == POP_NET ? 98 : 74;
    i32 ax = popover == POP_NET ? r_p_net.x + r_p_net.w : r_p_bt.x + r_p_bt.w;
    i32 px = clamp_i32(ax - pw, 8, (i32)sw - pw - 8), py = PANEL_H + 6;
    gfx_fill_rounded_rect(px, py, pw, ph, 10, C_BG_SEC);
    gfx_stroke_rounded_rect(px, py, pw, ph, 10, C_BORDER);
    if (popover == POP_NET) {
        bool eth = pci_has_ethernet(), wifi = pci_has_wifi();
        gui_draw_text(px + 14, py + 12, "Network", C_TEXT, 1);
        gfx_fill_rect_alpha(px + 14, py + 32, pw - 28, 1, C_BORDER);
        gui_draw_text(px + 14, py + 44, "Ethernet", C_MUTED, 1);
        gui_draw_text(px + pw - 80, py + 44, eth ? "Detected" : "Absent", eth ? C_OK : C_MUTED, 1);
        gui_draw_text(px + 14, py + 68, "Wi-Fi", C_MUTED, 1);
        gui_draw_text(px + pw - 80, py + 68, wifi ? "Detected" : "Absent", wifi ? C_OK : C_MUTED, 1);
    } else {
        bool bt = pci_has_bluetooth();
        gui_draw_text(px + 14, py + 12, "Bluetooth", C_TEXT, 1);
        gfx_fill_rect_alpha(px + 14, py + 32, pw - 28, 1, C_BORDER);
        gui_draw_text(px + 14, py + 46, "Controller", C_MUTED, 1);
        gui_draw_text(px + pw - 80, py + 46, bt ? "Detected" : "Absent", bt ? accent_color : C_MUTED, 1);
    }
}

static void draw_modal(void) {
    if (modal == MODAL_NONE) return;
    gfx_fill_rect_alpha(0, 0, (i32)sw, (i32)sh, 0x99101114u);
    i32 mw = 380, mh = 172, mx0 = ((i32)sw - mw) / 2, my0 = ((i32)sh - mh) / 2;
    gfx_fill_rounded_rect(mx0, my0, mw, mh, 14, C_BG_SEC);
    gfx_stroke_rounded_rect(mx0, my0, mw, mh, 14, C_BORDER);
    const char *q = (modal == MODAL_SHUTDOWN) ? "Shut down QNU?" : "Restart QNU?";
    const char *ok = (modal == MODAL_SHUTDOWN) ? "Shut Down" : "Restart";
    gui_draw_text_center(mx0 + mw / 2, my0 + 36, q, C_TEXT, 1);
    gui_draw_text_center(mx0 + mw / 2, my0 + 60, "An ACPI power request will be sent now.", C_MUTED, 1);
    rect_t bc = { mx0 + 28, my0 + 108, 156, 36 }, bo = { mx0 + 196, my0 + 108, 156, 36 };
    gfx_fill_rounded_rect(bc.x, bc.y, bc.w, bc.h, 8, C_ELEV);
    gui_draw_text_center(bc.x + 78, bc.y + 10, "Cancel", C_TEXT, 1);
    gfx_fill_rounded_rect(bo.x, bo.y, bo.w, bo.h, 8, modal == MODAL_SHUTDOWN ? 0xFFE5484Du : 0xFFD97706u);
    gui_draw_text_center(bo.x + 78, bo.y + 10, ok, 0xFFFFFFFFu, 1);
    if (left_pressed) {
        if (pt_in(bc, mx, my)) { modal = MODAL_NONE; needs_redraw = true; }
        else if (pt_in(bo, mx, my)) {
            ui_modal_t act = modal; modal = MODAL_NONE;
            if (act == MODAL_SHUTDOWN) acpi_shutdown(); else acpi_reboot();
        }
    }
}

/* ---- Input ---- */
static void handle_keys(void) {
    u32 k;
    while ((k = kbd_pop_key()) != 0) {
        needs_redraw = true;
        if (modal != MODAL_NONE) {
            if (k == 27) modal = MODAL_NONE;
            else if (k == '\n' || k == '\r') { if (modal == MODAL_SHUTDOWN) acpi_shutdown(); else acpi_reboot(); }
            continue;
        }
        if (launcher_open) {
            if (k == 27) { launcher_open = false; launcher_q_len = 0; launcher_q[0] = 0; }
            else if (k == QNU_KEY_UP && launcher_sel > 0) launcher_sel--;
            else if (k == QNU_KEY_DOWN && launcher_sel < 7) launcher_sel++;
            else if (k == '\n' || k == '\r') {
                i32 m = 0;
                for (i32 i = 0; i < LAUNCH_COUNT; i++) {
                    if (!str_contains_ci(LAUNCH_ITEMS[i].name, launcher_q) &&
                        !str_contains_ci(LAUNCH_ITEMS[i].cat, launcher_q)) continue;
                    if (m == launcher_sel) { run_launch_item(&LAUNCH_ITEMS[i]); break; }
                    m++;
                }
            } else if ((k == 8 || k == 127) && launcher_q_len > 0) {
                launcher_q[--launcher_q_len] = 0; launcher_sel = 0;
            } else if (k >= 32 && k < 127 && launcher_q_len < 30) {
                launcher_q[launcher_q_len++] = (char)k; launcher_q[launcher_q_len] = 0; launcher_sel = 0;
            }
            continue;
        }
        if (k == '\t' && view != VIEW_TERMINAL && view != VIEW_EDITOR) {
            launcher_open = true; launcher_sel = 0; launcher_q_len = 0; launcher_q[0] = 0; continue;
        }
        if (k == 27 && view == VIEW_EDITOR && gui_editor_key(k)) continue;
        if (k == 27) {
            if (popover != POP_NONE) popover = POP_NONE;
            else if (view != VIEW_WELCOME) switch_view(VIEW_WELCOME);
            continue;
        }
        if (view == VIEW_WELCOME) {
            if (k == '1') switch_view(VIEW_SETTINGS);
            else if (k == '2') switch_view(VIEW_DOCS);
            else if (k == '3') switch_view(VIEW_TERMINAL);
            else if (k == '4') switch_view(VIEW_EDITOR);
        } else if (view == VIEW_TERMINAL) {
            if (k == QNU_KEY_UP) term_scroll += 3;
            else if (k == QNU_KEY_DOWN) term_scroll -= 3;
            else if (k == QNU_KEY_PGUP) term_scroll += 12;
            else if (k == QNU_KEY_PGDN) term_scroll -= 12;
            else if (k < 128) { term_scroll = 0; shell_input_char((char)k); }
        } else if (view == VIEW_DOCS) {
            if (k == QNU_KEY_UP) doc_scroll_target -= 22;
            else if (k == QNU_KEY_DOWN) doc_scroll_target += 22;
            else if (k == QNU_KEY_PGUP) doc_scroll_target -= 160;
            else if (k == QNU_KEY_PGDN) doc_scroll_target += 160;
        } else if (view == VIEW_EDITOR) {
            if (!gui_editor_key(k)) switch_view(VIEW_WELCOME);
        } else if (view == VIEW_SETTINGS) {
            if (k == QNU_KEY_UP && set_tab > 0) set_tab--;
            else if (k == QNU_KEY_DOWN && set_tab < 9) set_tab++;
            else if (set_tab == 5) {
                if ((k == 8 || k == 127) && kbd_test_len > 0) kbd_test_len--;
                else if (k >= 32 && k < 0x100000u && kbd_test_len < 44) kbd_test[kbd_test_len++] = k;
            }
        }
    }
}

static void handle_clicks(void) {
    if (!left_pressed || modal != MODAL_NONE) return;
    if (pt_in(r_p_launcher, mx, my)) {
        launcher_open = !launcher_open; launcher_sel = 0; launcher_q_len = 0; launcher_q[0] = 0;
        popover = POP_NONE; needs_redraw = true; return;
    }
    if (launcher_open) return;
    if (pt_in(r_p_date, mx, my)) { set_tab = 8; switch_view(VIEW_SETTINGS); return; }
    if (pt_in(r_p_net, mx, my))  { popover = popover == POP_NET ? POP_NONE : POP_NET; needs_redraw = true; return; }
    if (pt_in(r_p_bt, mx, my))   { popover = popover == POP_BT ? POP_NONE : POP_BT; needs_redraw = true; return; }
    if (pt_in(r_p_restart, mx, my)) { popover = POP_NONE; modal = MODAL_RESTART; needs_redraw = true; return; }
    if (pt_in(r_p_power, mx, my))   { popover = POP_NONE; modal = MODAL_SHUTDOWN; needs_redraw = true; return; }
    if (popover != POP_NONE) { popover = POP_NONE; needs_redraw = true; }
    if (view != VIEW_WELCOME && pt_in(r_win_back, mx, my)) { switch_view(VIEW_WELCOME); return; }
    if (view == VIEW_TERMINAL) {
        if (term_tabs < 4 && pt_in(r_term_add_tab, mx, my)) { term_active_tab = term_tabs++; needs_redraw = true; return; }
        for (i32 i = 0; i < term_tabs; i++) {
            if (pt_in(r_term_tab[i], mx, my)) { term_active_tab = i; needs_redraw = true; return; }
        }
    }
    if (view == VIEW_WELCOME) {
        if (pt_in(r_cards[0], mx, my)) switch_view(VIEW_SETTINGS);
        else if (pt_in(r_cards[1], mx, my)) switch_view(VIEW_DOCS);
        else if (pt_in(r_cards[2], mx, my)) switch_view(VIEW_TERMINAL);
        else if (pt_in(r_cards[3], mx, my)) switch_view(VIEW_EDITOR);
    }
}

/* ---- Lifecycle ---- */
void gui_init(void) {
    sw = gfx_width(); sh = gfx_height();
    if (sw == 0 || sh == 0) { active = false; return; }
    mouse_set_bounds((i32)sw - 1, (i32)sh - 1);
    kbd_set_gui_capture(true);
    console_set_gfx_enabled(false);
    active = true; open_requested = false;
    view = VIEW_WELCOME; view_anim = 1000;
    enter_anim = animations_on ? 0 : 1000;
    wallpaper_dirty = true;
    last_tick = pit_get_ticks();
    last_con_ver = console_buf_get_version();
    gui_editor_init();
    needs_redraw = true;
}

bool gui_is_active(void) { return active; }
void gui_request_open(void) { open_requested = true; }

void gui_tick(void) {
    if (open_requested && !active) gui_init();
    if (!active) return;

    u64 now = pit_get_ticks();
    if (now - last_tick < 2) return;
    i32 dt = (i32)(now - last_tick); if (dt > 10) dt = 10;
    last_tick = now;

    mx = mouse_get_x(); my = mouse_get_y();
    u8 btn = mouse_get_buttons();
    left_down = (btn & 1) != 0;
    left_pressed = left_down && ((prev_btn & 1) == 0);
    left_released = !left_down && ((prev_btn & 1) != 0);
    prev_btn = btn;

    if (mx != prev_mx || my != prev_my || left_pressed || left_released || mouse_take_moved()) {
        prev_mx = mx; prev_my = my; needs_redraw = true;
    }

    handle_keys();
    handle_clicks();

    u32 cv = console_buf_get_version();
    if (cv != last_con_ver) { last_con_ver = cv; if (view == VIEW_TERMINAL) needs_redraw = true; }
    u32 sec = (u32)(now / 100);
    if (sec != last_sec) { last_sec = sec; needs_redraw = true; }
    if ((view == VIEW_TERMINAL || view == VIEW_EDITOR) && ((now % 35) < 2)) needs_redraw = true;

    i32 step = animations_on ? (dt * 75) : 1000;
    if (enter_anim < 1000) { enter_anim = step_toward(enter_anim, 1000, animations_on ? dt * 50 : 1000); needs_redraw = true; }
    if (view_anim < 1000)  { view_anim  = step_toward(view_anim, 1000, step); needs_redraw = true; }
    for (i32 i = 0; i < 4; i++) {
        i32 tgt = (view == VIEW_WELCOME && !launcher_open && modal == MODAL_NONE && pt_in(r_cards[i], mx, my)) ? 1000 : 0;
        if (card_hover[i] != tgt) { card_hover[i] = step_toward(card_hover[i], tgt, animations_on ? dt * 120 : 1000); needs_redraw = true; }
    }
    if (view == VIEW_DOCS && doc_scroll != doc_scroll_target) {
        doc_scroll = step_toward(doc_scroll, doc_scroll_target, animations_on ? (dt * 28 + 4) : 10000); needs_redraw = true;
    }
    if (view == VIEW_SETTINGS) {
        rect_t wt = get_win_rect(1000);
        i32 tgt = wt.y + 52 + set_tab * 36;
        if (set_pill_y != 0 && set_pill_y != tgt) { set_pill_y = step_toward(set_pill_y, tgt, animations_on ? (dt * 28 + 3) : 10000); needs_redraw = true; }
    }

    if (!needs_redraw && !wallpaper_dirty) return;
    needs_redraw = false;

    if (wallpaper_dirty) rebuild_wallpaper();
    if (!gfx_restore_wallpaper()) rebuild_wallpaper();

    draw_panel();
    if (view == VIEW_WELCOME) draw_welcome();
    else {
        rect_t win = get_win_rect(view_anim);
        if (view == VIEW_TERMINAL) draw_terminal(win);
        else if (view == VIEW_DOCS) draw_docs(win);
        else if (view == VIEW_SETTINGS) draw_settings(win);
        else if (view == VIEW_EDITOR) {
            gui_editor_ctx_t ectx = {
                .bg = C_BG, .bg_sec = C_BG_SEC, .elev = C_ELEV, .elev_hov = C_ELEV_HOV,
                .border = C_BORDER, .border_hi = C_BORDER_HI, .text = C_TEXT, .muted = C_MUTED,
                .accent = accent_color, .accent2 = C_ACC_VIO, .accent_soft = accent_soft,
                .ok = C_OK, .warn = C_WARN, .err = C_ERR,
                .mx = mx, .my = my, .sw = (i32)sw, .sh = (i32)sh,
                .left_down = left_down, .left_pressed = left_pressed, .left_released = left_released
            };
            gui_editor_render(win.x, win.y, win.w, win.h, &ectx);
            draw_back_btn(win);
        }
    }
    draw_popover();
    draw_launcher();
    draw_modal();

    if (brightness < 100) {
        u32 dim = (u32)((100 - brightness) * 210 / 100);
        gfx_fill_rect_alpha(0, 0, (i32)sw, (i32)sh, dim << 24);
    }
    gui_draw_cursor(mx, my);
    gfx_swap();
}
