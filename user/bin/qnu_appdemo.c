// user/bin/qnu_appdemo.c: first native QNU application-layer demo (Ring 3).
// Creates a composited window, renders the QNU branding mark and reacts to
// mouse/keyboard events through the native window ABI.
#include <qnu_app.h>

#define W 420
#define H 260
static u32 pixels[W * H];
static i32 mouse_x = -1, mouse_y = -1;
static u32 clicks = 0, keys = 0;

static void draw(u32 *buf, i32 w, i32 h, u64 frame) {
    for (i32 y = 0; y < h; y++) {
        u32 bg = 0xFF101114u + ((y * 6 / h) << 16) + ((y * 3 / h) << 8);
        for (i32 x = 0; x < w; x++) buf[y * w + x] = bg;
    }
    // Animated QNU ring (branding #A5B4FC)
    i32 cx = w / 2, cy = h / 2 - 10;
    u32 accent = 0xFFA5B4FCu, violet = 0xFFA78BFAu;
    for (i32 dy = -46; dy <= 46; dy++) {
        for (i32 dx = -46; dx <= 46; dx++) {
            i32 d2 = dx * dx + dy * dy;
            if (d2 >= 26 * 26 && d2 <= 38 * 38) {
                i32 ang = (i32)((frame / 4) % 360);
                buf[(cy + dy) * w + (cx + dx)] = ang < 180 ? accent : violet;
            } else if (dx > 18 && dy > 18 && dx < 44 && dy < 44) {
                buf[(cy + dy) * w + (cx + dx)] = violet;
            }
        }
    }
    // Progress strip responding to clicks and keys, cursor crosshair
    i32 fill = (i32)((frame / 2 + clicks * 17 + keys * 11) % (u32)(w - 40));
    for (i32 y = h - 28; y < h - 22; y++)
        for (i32 x = 20; x < 20 + fill; x++) buf[y * w + x] = accent;
    if (mouse_x >= 0 && mouse_x < w && mouse_y >= 0 && mouse_y < h) {
        for (i32 d = -6; d <= 6; d++) {
            buf[(mouse_y) * w + (mouse_x + d)] = 0xFFF3F4F6u;
            buf[(mouse_y + d) * w + (mouse_x)] = 0xFFF3F4F6u;
        }
    }
}

static void on_event(const qnu_app_event_t *ev) {
    if (ev->type == QNU_EV_MOVE || ev->type == QNU_EV_DOWN || ev->type == QNU_EV_UP) {
        mouse_x = ev->x;
        mouse_y = ev->y;
        if (ev->type == QNU_EV_DOWN) clicks++;
    } else if (ev->type == QNU_EV_KEY) {
        keys++;
    }
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    i32 id = (i32)qnu_window_create(140, 110, W, H, "QNU Native Application");
    if (id < 0) return 1;
    qnu_app_run(id, pixels, W, H, draw, on_event);
    qnu_window_destroy(id);
    return 0;
}
