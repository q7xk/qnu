// kernel/include/qnu/app_layer.h: native QNU application layer / compositor ABI.
// Qt's QPA plugin and KWin's native backend build on top of this interface.
#ifndef QNU_APP_LAYER_H
#define QNU_APP_LAYER_H

#include <qnu/types.h>

#define QNU_APP_MAX_WINDOWS 16
#define QNU_APP_MAX_EVENTS  64
#define QNU_APP_TITLE_MAX   64
#define QNU_APP_EVENT_SIZE  20

#define QNU_EV_NONE    0u
#define QNU_EV_KEY     1u
#define QNU_EV_MOVE    2u
#define QNU_EV_DOWN    3u
#define QNU_EV_UP      4u
#define QNU_EV_CLOSE   5u
#define QNU_EV_EXPOSE  6u

typedef struct {
    u32 type;
    i32 x;
    i32 y;
    u32 key;
    u32 buttons;
} qnu_app_event_t;

void app_layer_init(void);
i32  app_layer_window_create(i32 x, i32 y, i32 w, i32 h, const char *title);
i32  app_layer_window_destroy(i32 id);
i32  app_layer_window_present(i32 id, const u32 *buf, u32 count);
i32  app_layer_event_poll(i32 id, qnu_app_event_t *out, u32 max);
i32  app_layer_window_info(u32 *out_w, u32 *out_h, u32 *out_bpp);
void app_layer_inject_mouse(i32 x, i32 y, u32 buttons);
void app_layer_inject_key(u32 cp);
void app_layer_compose(void);
u32  app_layer_window_count(void);

#endif
