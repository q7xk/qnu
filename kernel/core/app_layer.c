// kernel/core/app_layer.c: native QNU application layer and window compositor.
// Provides the window/surface/event ABI used by userland apps, Qt QPA and KWin.
#include <qnu/app_layer.h>
#include <qnu/gfx.h>
#include <qnu/gui.h>
#include <qnu/mm.h>
#include <qnu/log.h>

typedef struct {
    bool used;
    i32 id;
    i32 x, y, w, h;
    char title[QNU_APP_TITLE_MAX];
    u32 *pixels;
    qnu_app_event_t events[QNU_APP_MAX_EVENTS];
    u32 head, tail, count;
    bool focused;
} app_win_t;

static app_win_t wins[QNU_APP_MAX_WINDOWS];
static i32 next_id = 1;
static i32 focused_id = -1;
static bool initialized = false;

#define AL_BG        0xFF101114u
#define AL_BG2       0xFF15171Eu
#define AL_PANEL     0xFF181A20u
#define AL_ELEV      0xFF20232Bu
#define AL_BORDER    0xFF2E3342u
#define AL_PRIMARY   0xFFA5B4FCu
#define AL_ACCENT    0xFFA78BFAu
#define AL_TEXT      0xFFF3F4F6u
#define AL_MUTED     0xFF9296A3u

static void push_event(app_win_t *win, qnu_app_event_t ev) {
    if (!win || win->count >= QNU_APP_MAX_EVENTS) return;
    win->events[win->tail] = ev;
    win->tail = (win->tail + 1) % QNU_APP_MAX_EVENTS;
    win->count++;
}

void app_layer_init(void) {
    if (initialized) return;
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) wins[i].used = false;
    next_id = 1;
    focused_id = -1;
    initialized = true;
    log_ok("Native application layer initialized");
}

i32 app_layer_window_create(i32 x, i32 y, i32 w, i32 h, const char *title) {
    app_layer_init();
    if (w < 32 || h < 32 || w > 4096 || h > 4096) return -1;
    i32 slot = -1;
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++)
        if (!wins[i].used) { slot = i; break; }
    if (slot < 0) return -2;

    u32 *pixels = (u32 *)kmalloc((size_t)(w * h * 4));
    if (!pixels) return -3;
    for (i32 i = 0; i < w * h; i++) pixels[i] = AL_ELEV;

    app_win_t *win = &wins[slot];
    win->used = true;
    win->id = next_id++;
    win->x = x; win->y = y; win->w = w; win->h = h;
    win->pixels = pixels;
    win->head = win->tail = win->count = 0;
    win->focused = true;
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++)
        if (wins[i].used) wins[i].focused = false;
    win->focused = true;
    focused_id = win->id;
    int n = 0;
    if (title) {
        while (title[n] && n < QNU_APP_TITLE_MAX - 1) { win->title[n] = title[n]; n++; }
    }
    win->title[n] = 0;
    qnu_app_event_t ev = { QNU_EV_EXPOSE, 0, 0, 0, 0 };
    push_event(win, ev);
    return win->id;
}

i32 app_layer_window_destroy(i32 id) {
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) {
        if (wins[i].used && wins[i].id == id) {
            if (wins[i].pixels) kfree(wins[i].pixels);
            wins[i].used = false;
            wins[i].pixels = 0;
            if (focused_id == id) focused_id = -1;
            return 0;
        }
    }
    return -1;
}

i32 app_layer_window_present(i32 id, const u32 *buf, u32 count) {
    if (!buf) return -1;
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) {
        if (wins[i].used && wins[i].id == id) {
            u32 need = (u32)(wins[i].w * wins[i].h);
            if (count > need) count = need;
            for (u32 p = 0; p < count; p++) wins[i].pixels[p] = buf[p];
            return (i32)count;
        }
    }
    return -2;
}

i32 app_layer_event_poll(i32 id, qnu_app_event_t *out, u32 max) {
    if (!out) return -1;
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) {
        if (wins[i].used && wins[i].id == id) {
            u32 n = 0;
            while (n < max && wins[i].count > 0) {
                out[n++] = wins[i].events[wins[i].head];
                wins[i].head = (wins[i].head + 1) % QNU_APP_MAX_EVENTS;
                wins[i].count--;
            }
            return (i32)n;
        }
    }
    return -2;
}

i32 app_layer_window_info(u32 *out_w, u32 *out_h, u32 *out_bpp) {
    if (out_w) *out_w = gfx_width();
    if (out_h) *out_h = gfx_height();
    if (out_bpp) *out_bpp = 32;
    return 0;
}

u32 app_layer_window_count(void) {
    u32 n = 0;
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) if (wins[i].used) n++;
    return n;
}

void app_layer_inject_mouse(i32 x, i32 y, u32 buttons) {
    // Deliver to the focused window in content-relative coordinates.
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) {
        if (!wins[i].used || wins[i].id != focused_id) continue;
        qnu_app_event_t ev;
        ev.type = (buttons & 1) ? QNU_EV_DOWN : ((buttons & 2) ? QNU_EV_UP : QNU_EV_MOVE);
        ev.x = x - wins[i].x;
        ev.y = y - wins[i].y - 30;
        ev.key = 0;
        ev.buttons = buttons;
        push_event(&wins[i], ev);
        return;
    }
}

void app_layer_inject_key(u32 cp) {
    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) {
        if (wins[i].used && wins[i].focused) {
            qnu_app_event_t ev = { QNU_EV_KEY, 0, 0, cp, 0 };
            push_event(&wins[i], ev);
            return;
        }
    }
}

static void al_blit(u32 *pixels, i32 x, i32 y, i32 w, i32 h, i32 src_w) {
    u32 fw = gfx_width(), fh = gfx_height();
    for (i32 row = 0; row < h; row++) {
        i32 dy = y + row;
        if (dy < 0 || dy >= (i32)fh) continue;
        for (i32 col = 0; col < w; col++) {
            i32 dx = x + col;
            if (dx < 0 || dx >= (i32)fw) continue;
            u32 c = pixels[row * src_w + col];
            u32 a = c >> 24;
            if (!a) continue;
            if (a == 255) gfx_put_pixel((u32)dx, (u32)dy, c & 0x00FFFFFFu);
            else gfx_blend_pixel(dx, dy, c);
        }
    }
}

void app_layer_compose(void) {
    if (!initialized || app_layer_window_count() == 0) return;
    u32 w = gfx_width(), h = gfx_height();
    gfx_fill_gradient_v(0, 0, (i32)w, (i32)h, AL_BG, AL_BG2);
    for (i32 gy = 32; gy < (i32)h; gy += 48)
        for (i32 gx = 32; gx < (i32)w; gx += 48)
            gfx_blend_pixel(gx, gy, 0x14A5B4FCu);

    // Top panel (branding bar)
    gfx_fill_rect_alpha(0, 0, (i32)w, 30, AL_PANEL);
    gfx_fill_rect_alpha(0, 30, (i32)w, 1, AL_BORDER);
    gui_draw_qnu_logo(18, 15, 9, AL_PRIMARY, AL_PANEL);
    gui_draw_text(34, 7, "QNU", AL_TEXT, 1);
    gui_draw_text(72, 7, "Application Layer", AL_MUTED, 1);
    char info[48];
    int n = 0;
    const char *prefix = "Windows: ";
    while (prefix[n]) { info[n] = prefix[n]; n++; }
    u32 cnt = app_layer_window_count();
    info[n++] = (char)('0' + (cnt % 10));
    info[n] = 0;
    gui_draw_text((i32)w - 100, 7, info, AL_MUTED, 1);

    for (int i = 0; i < QNU_APP_MAX_WINDOWS; i++) {
        if (!wins[i].used) continue;
        app_win_t *win = &wins[i];
        i32 wx = win->x, wy = win->y;
        gfx_draw_shadow(wx, wy + 4, win->w, win->h + 30, 10, 4, 50);
        gfx_fill_rounded_rect(wx, wy, win->w, win->h + 30, 10,
                              win->focused ? AL_ELEV : AL_PANEL);
        gfx_stroke_rounded_rect(wx, wy, win->w, win->h + 30, 10,
                                win->focused ? AL_PRIMARY : AL_BORDER);
        gui_draw_text(wx + 12, wy + 7, win->title, win->focused ? AL_TEXT : AL_MUTED, 1);
        gfx_fill_rect_alpha(wx + 1, wy + 29, win->w - 2, 1, AL_BORDER);
        if (win->pixels)
            al_blit(win->pixels, wx + 1, wy + 30, win->w - 2, win->h, win->w);
    }
}
