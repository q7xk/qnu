// user/lib/qnu_app.h: userland client API for the native QNU application layer.
#ifndef QNU_USER_APP_H
#define QNU_USER_APP_H
#include "syscall.h"
typedef unsigned int u32;
typedef int i32;

#define QNU_EV_NONE   0u
#define QNU_EV_KEY    1u
#define QNU_EV_MOVE   2u
#define QNU_EV_DOWN   3u
#define QNU_EV_UP     4u
#define QNU_EV_CLOSE  5u
#define QNU_EV_EXPOSE 6u

typedef struct {
    u32 type;
    i32 x;
    i32 y;
    u32 key;
    u32 buttons;
} qnu_app_event_t;

static inline i64 qnu_window_create(i32 x, i32 y, i32 w, i32 h, const char *title) {
    return sys5(500, x, y, w, h, (i64)title);
}
static inline i64 qnu_window_destroy(i32 id) { return sys1(501, id); }
static inline i64 qnu_window_present(i32 id, const u32 *argb, u32 count) {
    return sys3(502, id, (i64)argb, count);
}
static inline i64 qnu_event_poll(i32 id, qnu_app_event_t *out, u32 max) {
    return sys3(503, id, (i64)out, max);
}
static inline i64 qnu_display_info(u32 *w, u32 *h, u32 *bpp) {
    return sys3(504, (i64)w, (i64)h, (i64)bpp);
}
static inline void qnu_yield(void) { sys0(24); }

typedef void (*qnu_draw_cb)(u32 *pixels, i32 w, i32 h, u64 frame);
typedef void (*qnu_event_cb)(const qnu_app_event_t *ev);

static inline void qnu_app_run(i32 id, u32 *pixels, i32 w, i32 h,
                               qnu_draw_cb draw, qnu_event_cb on_event) {
    u64 frame = 0;
    for (;;) {
        qnu_app_event_t evs[16];
        i64 n = qnu_event_poll(id, evs, 16);
        for (i64 i = 0; i < n; i++) {
            if (on_event) on_event(&evs[i]);
            if (evs[i].type == QNU_EV_CLOSE) return;
        }
        if (draw) {
            draw(pixels, w, h, frame);
            qnu_window_present(id, pixels, (u32)(w * h));
        }
        qnu_yield();
        frame++;
    }
}

#endif
