// kernel/include/qnu/gui.h: Plymouth boot splash, font, icons, localization, docs, and macOS Recovery-style UI.
#ifndef QNU_GUI_H
#define QNU_GUI_H

#include <qnu/types.h>

/* ---- Plymouth Boot Splash ---- */
void plymouth_init(void);
void plymouth_update(u32 percent, const char *status);
void plymouth_finish(void);

/* ---- Graphical UI Lifecycle ---- */
void gui_init(void);
void gui_tick(void);
bool gui_is_active(void);
void gui_request_open(void);

/* ---- Font & Text Helpers (UTF-8, Turkish & European Latin support) ---- */
i32 gui_text_width(const char *s, i32 scale);
void gui_draw_text(i32 x, i32 y, const char *s, u32 argb, i32 scale);
void gui_draw_text_center(i32 cx, i32 y, const char *s, u32 argb, i32 scale);
void gui_draw_char_cp(i32 x, i32 y, u32 cp, u32 argb, i32 scale);
void gui_draw_codepoint_buf(i32 x, i32 y, const u32 *cps, i32 count, u32 argb, i32 scale);

/* ---- Crisp Procedural Icons ---- */
void gui_draw_qnu_logo(i32 cx, i32 cy, i32 radius, u32 accent, u32 bg_cutout);
void gui_draw_icon_terminal(i32 x, i32 y, i32 size);
void gui_draw_icon_editor(i32 x, i32 y, i32 size);
void gui_draw_icon_docs(i32 x, i32 y, i32 size);
void gui_draw_icon_settings(i32 x, i32 y, i32 size);
void gui_draw_icon_back(i32 cx, i32 cy, u32 argb);
void gui_draw_icon_wifi(i32 cx, i32 cy, bool connected, u32 argb);
void gui_draw_icon_ethernet(i32 cx, i32 cy, bool connected, u32 argb);
void gui_draw_icon_bluetooth(i32 cx, i32 cy, bool active, u32 argb);
void gui_draw_icon_power(i32 cx, i32 cy, u32 argb);
void gui_draw_icon_restart(i32 cx, i32 cy, u32 argb);
void gui_draw_icon_sidebar(i32 cx, i32 cy, i32 which, u32 argb);
void gui_draw_cursor(i32 x, i32 y);

/* ---- Localization (EN, TR, DE, FR, ES) ---- */
typedef enum {
    LANG_EN = 0,
    LANG_TR = 1,
    LANG_DE = 2,
    LANG_FR = 3,
    LANG_ES = 4,
    LANG_COUNT = 5
} gui_lang_t;

typedef struct {
    const char *code;
    const char *native_name;
    const char *welcome;
    const char *subtitle;
    const char *hint_bottom;
    const char *app_terminal;
    const char *app_terminal_desc;
    const char *app_docs;
    const char *app_docs_desc;
    const char *app_settings;
    const char *app_settings_desc;
    const char *term_title;
    const char *term_hint;
    const char *docs_title;
    const char *settings_title;
    const char *set_language;
    const char *set_keyboard;
    const char *set_display;
    const char *set_datetime;
    const char *set_about;
    const char *lang_desc;
    const char *kbd_desc;
    const char *kbd_test_label;
    const char *kbd_test_placeholder;
    const char *disp_desc;
    const char *disp_theme;
    const char *disp_brightness;
    const char *disp_animations;
    const char *disp_resolution;
    const char *theme_aurora;
    const char *theme_midnight;
    const char *theme_silver;
    const char *dt_desc;
    const char *dt_tz;
    const char *dt_format;
    const char *dt_adjust;
    const char *about_desc;
    const char *about_os;
    const char *about_version;
    const char *about_arch;
    const char *about_kernel;
    const char *about_boot;
    const char *about_memory;
    const char *about_cpu;
    const char *about_pci;
    const char *about_uptime;
    const char *net_title;
    const char *net_eth;
    const char *net_wifi;
    const char *net_detected;
    const char *net_none;
    const char *bt_title;
    const char *bt_status;
    const char *btn_shutdown;
    const char *btn_restart;
    const char *btn_cancel;
    const char *confirm_shutdown;
    const char *confirm_restart;
    const char *confirm_sub;
    const char *on_label;
    const char *off_label;
    const char *back_label;
} gui_strings_t;

const gui_strings_t *gui_i18n_get(gui_lang_t lang);

/* ---- Documentation Viewer Data ---- */
typedef struct {
    const char *title;
    const char *category;
    const char *lines[42];
    u32 line_count;
} doc_chapter_t;

u32 gui_docs_count(void);
const doc_chapter_t *gui_docs_get(u32 idx);

/* ---- Internal Keyboard Constants (matches keyboard.rs) ---- */
#define QNU_KEY_UP    0x100001u
#define QNU_KEY_DOWN  0x100002u
#define QNU_KEY_LEFT  0x100003u
#define QNU_KEY_RIGHT 0x100004u
#define QNU_KEY_PGUP  0x100005u
#define QNU_KEY_PGDN  0x100006u
#define QNU_KEY_HOME  0x100007u
#define QNU_KEY_END   0x100008u
#define QNU_KEY_DEL   0x100009u

/* Rust input / graphics / power externs used by GUI */
void kbd_set_gui_capture(bool enabled);
u32 kbd_pop_key(void);
void kbd_set_layout(u32 idx);
u32 kbd_get_layout(void);
u32 kbd_layout_count(void);
const char *kbd_layout_code(u32 idx);
const char *kbd_layout_label(u32 idx);

void mouse_set_bounds(i32 max_x, i32 max_y);
i32 mouse_get_x(void);
i32 mouse_get_y(void);
u8 mouse_get_buttons(void);
bool mouse_take_moved(void);

u64 pit_get_ticks(void);

#endif
