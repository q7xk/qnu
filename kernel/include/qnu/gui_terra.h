// kernel/include/qnu/gui_terra.h: Terra desktop shell (Flutter design -> C/Rust/Zig).
#ifndef QNU_GUI_TERRA_H
#define QNU_GUI_TERRA_H

#include <qnu/types.h>

/* Action codes returned by terra_take_action() */
#define TERRA_ACT_NONE       0
#define TERRA_ACT_LAUNCHER   1
#define TERRA_ACT_APP_BASE   10 /* +0..5 dock applications */
#define TERRA_ACT_WS_BASE    20 /* +0..2 workspace switcher dots */
#define TERRA_ACT_NOTIF      30
#define TERRA_ACT_STATUS     31
#define TERRA_ACT_WEATHER    32

#define TERRA_DOCK_APPS 6
#define TERRA_WORKSPACES 3

typedef struct {
    i32 mx, my;
    bool left_down, left_pressed, left_released;
    bool show_desktop;  /* draw the large clock/weather widget (hidden under app windows) */
    i32 enter_anim;     /* 0..1000 */
    i32 active_app;     /* 0 = desktop, 1..6 = dock app index + 1 */
    i32 workspace;      /* 0..2 */
} terra_ctx_t;

void terra_layout_init(u32 w, u32 h);
i32 terra_bar_h(void);
i32 terra_dock_top(void);
void terra_draw_wallpaper(u32 *buf, u32 w, u32 h, u32 stride);
void terra_handle_click(const terra_ctx_t *ctx);
void terra_render_shell(const terra_ctx_t *ctx);
void terra_render_popover(const terra_ctx_t *ctx);
void terra_render_dock(const terra_ctx_t *ctx);
void terra_render(const terra_ctx_t *ctx);
i32 terra_take_action(void);

/* Rust formatters (kernel/rust/src/terra.rs) */
u32 terra_weekday(u16 year, u8 month, u8 day);
void terra_date_spaced(char *out, u32 cap, u16 year, u8 month, u8 day);
void terra_date_short(char *out, u32 cap, u16 year, u8 month, u8 day);
void terra_clock(char *out, u32 cap, u8 hour, u8 minute);

#endif
