// kernel/include/qnu/gui_editor.h: native QNU source/text editor for the graphical desktop.
#ifndef QNU_GUI_EDITOR_H
#define QNU_GUI_EDITOR_H

#include <qnu/types.h>

/* Palette and immediate-mode pointer state passed in by the desktop compositor. */
typedef struct {
    u32 bg, bg_sec, elev, elev_hov;
    u32 border, border_hi, text, muted;
    u32 accent, accent2, accent_soft, ok, warn, err;
    i32 mx, my, sw, sh;
    bool left_down, left_pressed, left_released;
} gui_editor_ctx_t;

/* Lifecycle: seeds /Desktop, then renders and handles input while the view is open. */
void gui_editor_init(void);
void gui_editor_render(i32 x, i32 y, i32 w, i32 h, const gui_editor_ctx_t *ctx);
bool gui_editor_key(u32 k);

/* Status for the desktop launcher / diagnostics. */
const char *gui_editor_current_path(void);
u32 gui_editor_buffer_size(void);
bool gui_editor_is_dirty(void);

#endif
