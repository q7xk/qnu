// kernel/gui/gui_editor.c: native QNU desktop source/text editor.
// Features: VFS file browser, UTF-8 buffer, multi-line editing with auto-indent,
// syntax highlighting (C / Zig / Rust / Markdown / shell), find, open/save-as prompts,
// line numbers, scrollbars, and keyboard/mouse navigation.
#include <qnu/gui.h>
#include <qnu/gui_editor.h>
#include <qnu/gfx.h>
#include <qnu/vfs.h>
#include <qnu/mm.h>
#include <qnu/types.h>

#define ED_LINE_H      16
#define ED_CHAR_W      8
#define ED_GUTTER_W    46
#define ED_SIDEBAR_W   206
#define ED_TOOLBAR_H   44
#define ED_STATUS_H    24
#define ED_MAX_BYTES   (256u * 1024u)
#define ED_MAX_DIR     256
#define ED_MAX_NAME    64
#define ED_MAX_PATH    128
#define ED_TAB_SPACES  4

typedef enum {
    PROMPT_NONE = 0,
    PROMPT_OPEN = 1,
    PROMPT_SAVEAS = 2,
    PROMPT_FIND = 3
} ed_prompt_t;

typedef struct { i32 x, y, w, h; } ed_rect_t;

typedef struct {
    char name[ED_MAX_NAME];
    u32 type;
    u64 size;
} ed_entry_t;

/* ---- Editor State ---- */
static u8 *ed_buf = 0;
static u32 ed_len = 0;
static u32 ed_cap = 0;
static u32 ed_cur = 0;
static u32 ed_scroll_line = 0;
static i32 ed_scroll_col = 0;
static i32 ed_want_col = -1;
static bool ed_dirty = false;
static char ed_path[ED_MAX_PATH];
static char ed_dir[ED_MAX_PATH] = "/";
static char ed_status[ED_MAX_PATH];
static u64 ed_status_until = 0;
static u64 ed_last_edit = 0;

static ed_entry_t ed_entries[ED_MAX_DIR];
static u32 ed_entry_count = 0;
static u32 ed_dir_scroll = 0;
static i32 ed_dir_selected = -1;
static bool ed_dir_dragging = false;
static bool ed_v_dragging = false;
static bool ed_h_dragging = false;

static ed_prompt_t ed_prompt = PROMPT_NONE;
static char ed_prompt_buf[ED_MAX_PATH];
static u32 ed_prompt_len = 0;
static bool ed_prompt_fresh_default = false;
static u32 ed_find_start = 0xffffffffu;
static u32 ed_find_len = 0;
static char ed_find_query[64];
static u32 ed_find_qlen = 0;

static gui_editor_ctx_t ed_ctx;
static bool ed_initialized = false;
static void ed_refresh_dir(void);

/* Cached hit rectangles (immediate-mode pointer hit-testing). */
static ed_rect_t r_new, r_open, r_save, r_find, r_up;
static ed_rect_t r_sidebar_sb, r_text_sb, r_h_sb;
static ed_rect_t r_prompt_ok, r_prompt_cancel;

/* ---- Small helpers (freestanding) ---- */
static u32 ed_strlen(const char *s) {
    u32 n = 0;
    while (s && s[n]) n++;
    return n;
}
static void ed_strcpy(char *dst, u32 cap, const char *src) {
    if (!dst || cap == 0) return;
    u32 i = 0;
    while (src && src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}
static bool ed_strncmp(const char *a, const char *b, u32 n) {
    for (u32 i = 0; i < n; i++) {
        if (a[i] != b[i]) return false;
        if (!a[i]) return true;
    }
    return true;
}
static void ed_copy(u8 *dst, const u8 *src, u32 n) {
    for (u32 i = 0; i < n; i++) dst[i] = src[i];
}
static void ed_move(u8 *dst, const u8 *src, u32 n) {
    if (dst == src || n == 0) return;
    if (dst < src) {
        for (u32 i = 0; i < n; i++) dst[i] = src[i];
    } else {
        for (u32 i = n; i > 0; i--) dst[i - 1] = src[i - 1];
    }
}
static bool ed_pt(i32 x, i32 y, i32 w, i32 h, i32 px, i32 py) {
    return px >= x && px < x + w && py >= y && py < y + h;
}
static void ed_clear_rect(void) {
    r_new = r_open = r_save = r_find = r_up = (ed_rect_t){0, 0, 0, 0};
    r_sidebar_sb = r_text_sb = r_h_sb = (ed_rect_t){0, 0, 0, 0};
    r_prompt_ok = r_prompt_cancel = (ed_rect_t){0, 0, 0, 0};
}
static i32 ed_clamp(i32 v, i32 lo, i32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
static void ed_set_status(const char *s) {
    ed_strcpy(ed_status, sizeof(ed_status), s);
    ed_status_until = pit_get_ticks() + 400; /* 4 seconds */
}

/* ---- UTF-8 helpers ---- */
static u32 ed_utf8_len(const u8 *p, u32 avail) {
    if (!p || avail == 0 || p[0] == 0) return 0;
    u8 b = p[0];
    if (b < 0x80u) return 1;
    u32 need = (b >= 0xF0u) ? 4 : ((b >= 0xE0u) ? 3 : ((b >= 0xC0u) ? 2 : 1));
    if (need > avail) return 1;
    for (u32 i = 1; i < need; i++) {
        if ((p[i] & 0xC0u) != 0x80u) return 1;
    }
    return need;
}
static u32 ed_utf8_cp(const u8 *p, u32 avail) {
    u32 n = ed_utf8_len(p, avail);
    if (n == 0) return 0;
    if (n == 1) return p[0];
    u32 cp = p[0] & (n == 2 ? 0x1Fu : (n == 3 ? 0x0Fu : 0x07u));
    for (u32 i = 1; i < n; i++) cp = (cp << 6) | (p[i] & 0x3Fu);
    return cp;
}
static u32 ed_utf8_encode(u32 cp, u8 out[4]) {
    if (cp < 0x80u) { out[0] = (u8)cp; return 1; }
    if (cp < 0x800u) {
        out[0] = (u8)(0xC0u | (cp >> 6));
        out[1] = (u8)(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u && !(cp >= 0xD800u && cp <= 0xDFFFu)) {
        out[0] = (u8)(0xE0u | (cp >> 12));
        out[1] = (u8)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (u8)(0x80u | (cp & 0x3Fu));
        return 3;
    }
    if (cp <= 0x10FFFFu) {
        out[0] = (u8)(0xF0u | (cp >> 18));
        out[1] = (u8)(0x80u | ((cp >> 12) & 0x3Fu));
        out[2] = (u8)(0x80u | ((cp >> 6) & 0x3Fu));
        out[3] = (u8)(0x80u | (cp & 0x3Fu));
        return 4;
    }
    out[0] = '?';
    return 1;
}
static u32 ed_prev_char(u32 off) {
    if (off == 0) return 0;
    if (off >= 2 && ed_buf[off - 2] == '\r' && ed_buf[off - 1] == '\n') return off - 2;
    u32 start = off - 1;
    while (start > 0 && off - start < 4 && (ed_buf[start] & 0xC0u) == 0x80u) start--;
    return start;
}
static u32 ed_next_char(u32 off) {
    if (off >= ed_len) return ed_len;
    if (off + 1 < ed_len && ed_buf[off] == '\r' && ed_buf[off + 1] == '\n') return off + 2;
    u32 n = ed_utf8_len(ed_buf + off, ed_len - off);
    return off + (n ? n : 1);
}

/* ---- Line / column geometry ---- */
static u32 ed_line_start(u32 off) {
    if (off > ed_len) off = ed_len;
    while (off > 0 && ed_buf[off - 1] != '\n') off--;
    return off;
}
static u32 ed_line_end(u32 off) {
    if (off > ed_len) off = ed_len;
    while (off < ed_len && ed_buf[off] != '\n') off++;
    return off;
}
static u32 ed_line_index(u32 off) {
    if (off > ed_len) off = ed_len;
    u32 line = 0;
    for (u32 i = 0; i < off; i++) if (ed_buf[i] == '\n') line++;
    return line;
}
static u32 ed_line_count(void) {
    if (ed_len == 0) return 1;
    u32 n = 1;
    for (u32 i = 0; i < ed_len; i++) if (ed_buf[i] == '\n') n++;
    if (ed_buf[ed_len - 1] == '\n') n--; /* trailing newline does not start a blank line */
    return n ? n : 1;
}
static u32 ed_offset_of_line(u32 idx) {
    u32 line = 0, i = 0;
    while (i < ed_len && line < idx) {
        if (ed_buf[i] == '\n') line++;
        i++;
    }
    return i;
}
static i32 ed_visual_width(u32 from, u32 to) {
    i32 col = 0;
    for (u32 i = from; i < to && i < ed_len; ) {
        u32 n = ed_utf8_len(ed_buf + i, ed_len - i);
        if (n == 0) n = 1;
        if (ed_buf[i] == '\t') col += ED_TAB_SPACES - (col % ED_TAB_SPACES);
        else col++;
        i += n;
    }
    return col;
}
static i32 ed_cursor_col(void) {
    return ed_visual_width(ed_line_start(ed_cur), ed_cur);
}
static u32 ed_line_col_to_off(u32 start, u32 end, i32 target_col) {
    i32 col = 0;
    u32 i = start;
    while (i < end) {
        u32 n = ed_utf8_len(ed_buf + i, end - i);
        if (n == 0) n = 1;
        i32 step = (ed_buf[i] == '\t') ? (ED_TAB_SPACES - (col % ED_TAB_SPACES)) : 1;
        if (col + step > target_col) return i;
        col += step;
        i += n;
    }
    return end;
}

/* ---- Buffer growth & mutation ---- */
static bool ed_reserve(u32 need) {
    if (need <= ed_cap) return true;
    if (need > ED_MAX_BYTES) return false;
    u32 cap = ed_cap ? ed_cap : 4096;
    while (cap < need) {
        if (cap > ED_MAX_BYTES / 2) { cap = ED_MAX_BYTES; break; }
        cap *= 2;
    }
    if (cap < need) cap = need;
    u8 *nb = (u8 *)kmalloc(cap);
    if (!nb) return false;
    if (ed_buf && ed_len) ed_copy(nb, ed_buf, ed_len);
    if (ed_buf) kfree(ed_buf);
    ed_buf = nb;
    ed_cap = cap;
    return true;
}
static bool ed_insert(u32 at, const u8 *src, u32 n) {
    if (n == 0) return true;
    if (at > ed_len) at = ed_len;
    if (!ed_reserve(ed_len + n)) {
        ed_set_status("Buffer limit reached (256 KB)");
        return false;
    }
    if (at < ed_len) ed_move(ed_buf + at + n, ed_buf + at, ed_len - at);
    ed_copy(ed_buf + at, src, n);
    ed_len += n;
    ed_cur = at + n;
    ed_dirty = true;
    ed_last_edit = pit_get_ticks();
    return true;
}
static void ed_delete(u32 from, u32 to) {
    if (from >= to || to > ed_len) return;
    ed_move(ed_buf + from, ed_buf + to, ed_len - to);
    ed_len -= to - from;
    ed_cur = from;
    ed_dirty = true;
    ed_last_edit = pit_get_ticks();
}
static void ed_ensure_visible(i32 view_lines, i32 view_cols) {
    u32 line = ed_line_index(ed_cur);
    if (line < ed_scroll_line) ed_scroll_line = line;
    if (view_lines > 0 && line >= ed_scroll_line + (u32)view_lines) {
        ed_scroll_line = line - (u32)view_lines + 1;
    }
    i32 col = ed_cursor_col();
    if (col < ed_scroll_col) ed_scroll_col = col;
    if (view_cols > 0 && col >= ed_scroll_col + view_cols) ed_scroll_col = col - view_cols + 1;
    if (ed_scroll_col < 0) ed_scroll_col = 0;
}
static void ed_vertical_move(i32 delta) {
    u32 line = ed_line_index(ed_cur);
    i64 target = (i64)line + delta;
    if (target < 0) target = 0;
    u32 count = ed_line_count();
    if (target >= (i64)count) target = (i64)count - 1;
    if (ed_want_col < 0) ed_want_col = ed_cursor_col();
    u32 start = ed_offset_of_line((u32)target);
    u32 end = ed_line_end(start);
    ed_cur = ed_line_col_to_off(start, end, ed_want_col);
}
static void ed_auto_indent(u32 ls) {
    u32 i = ls;
    while (i < ed_len && ed_buf[i] != '\n' && (ed_buf[i] == ' ' || ed_buf[i] == '\t')) i++;
    if (i > ls) ed_insert(ed_cur, ed_buf + ls, i - ls);
}

/* ---- Buffer commands ---- */
static void ed_backspace(void) {
    if (ed_cur == 0) return;
    u32 p = ed_prev_char(ed_cur);
    ed_delete(p, ed_cur);
    ed_want_col = -1;
}
static void ed_delete_forward(void) {
    if (ed_cur >= ed_len) return;
    u32 n = ed_next_char(ed_cur);
    ed_delete(ed_cur, n);
    ed_want_col = -1;
}
static void ed_enter(void) {
    ed_want_col = -1;
    u32 ls = ed_line_start(ed_cur);
    u8 nl = '\n';
    if (!ed_insert(ed_cur, &nl, 1)) return;
    ed_auto_indent(ls);
}
static void ed_tab(void) {
    u8 spaces[ED_TAB_SPACES] = {' ', ' ', ' ', ' '};
    ed_insert(ed_cur, spaces, ED_TAB_SPACES);
    ed_want_col = -1;
}
static void ed_kill_line(void) {
    u32 ls = ed_line_start(ed_cur);
    u32 le = ed_line_end(ed_cur);
    if (le < ed_len && ed_buf[le] == '\n') le++;
    ed_delete(ls, le);
    ed_want_col = -1;
}
static void ed_move_home(void) { ed_cur = ed_line_start(ed_cur); ed_want_col = -1; }
static void ed_move_end(void) { ed_cur = ed_line_end(ed_cur); ed_want_col = -1; }
static void ed_move_left(void) {
    if (ed_cur > 0) { ed_cur = ed_prev_char(ed_cur); ed_want_col = -1; }
}
static void ed_move_right(void) {
    if (ed_cur < ed_len) { ed_cur = ed_next_char(ed_cur); ed_want_col = -1; }
}
static void ed_find_next(void) {
    if (ed_find_qlen == 0 || ed_len == 0) return;
    u32 n = ed_find_qlen;
    for (u32 step = 1; step <= ed_len; step++) {
        u32 pos = (ed_cur + step) % ed_len;
        if (pos + n > ed_len) continue;
        bool hit = true;
        for (u32 i = 0; i < n; i++) {
            char a = (char)ed_buf[pos + i];
            char b = ed_find_query[i];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) { hit = false; break; }
        }
        if (hit) {
            ed_cur = pos;
            ed_find_start = pos;
            ed_find_len = n;
            ed_want_col = -1;
            char msg[96]; i32 p = 0;
            const char *pre = "Found at line ";
            while (*pre && p < 80) msg[p++] = *pre++;
            u32 ln = ed_line_index(pos) + 1;
            char tmp[12]; i32 tn = 0;
            if (ln == 0) tmp[tn++] = '0';
            while (ln > 0 && tn < 10) { tmp[tn++] = (char)('0' + (ln % 10)); ln /= 10; }
            while (tn > 0 && p < 86) msg[p++] = tmp[--tn];
            msg[p] = 0;
            ed_set_status(msg);
            return;
        }
    }
    ed_set_status("No further match");
}

/* ---- VFS file & directory helpers ---- */
static void ed_join(char *dst, u32 cap, const char *dir, const char *name) {
    u32 d = ed_strlen(dir);
    while (d > 1 && dir[d - 1] == '/') d--;
    ed_copy((u8 *)dst, (const u8 *)dir, d);
    u32 p = d;
    if (p == 0 || dst[p - 1] != '/') dst[p++] = '/';
    u32 i = 0;
    while (name[i] && p + 1 < cap) dst[p++] = name[i++];
    dst[p] = 0;
}
static bool ed_ensure_parent(const char *path) {
    char part[ED_MAX_PATH];
    u32 p = 0;
    part[0] = 0;
    for (u32 i = 0; path[i] && p + 2 < sizeof(part); i++) {
        if (path[i] == '/') {
            if (p > 0) {
                part[p] = 0;
                vfs_node_t *n = vfs_lookup(part);
                if (!n) vfs_mkdir(part);
            }
            part[p++] = '/';
            part[p] = 0;
        } else {
            part[p++] = path[i];
            part[p] = 0;
        }
    }
    return true;
}
static bool ed_write_file(const char *path) {
    if (!path || !path[0] || path[0] != '/') {
        ed_set_status("Path must start with /");
        return false;
    }
    ed_ensure_parent(path);
    vfs_node_t *n = vfs_lookup(path);
    if (n && n->type != VFS_FILE) {
        ed_set_status("Target is a directory");
        return false;
    }
    if (!n) n = vfs_create(path, VFS_FILE);
    if (!n) {
        ed_set_status("Cannot create file");
        return false;
    }
    /* vfs_write appends/extends but does not truncate: reset size first. */
    n->size = 0;
    n->checksum = 0;
    int wr = vfs_write(n, 0, ed_buf ? ed_buf : (const u8 *)"", ed_len);
    if (wr < 0 || (u32)wr != ed_len) {
        ed_set_status("Write failed");
        return false;
    }
    ed_strcpy(ed_path, sizeof(ed_path), path);
    ed_dirty = false;
    ed_refresh_dir();
    char msg[ED_MAX_PATH]; i32 m = 0;
    const char *s = "Saved ";
    while (*s && m < 110) msg[m++] = *s++;
    u32 v = ed_len; char tmp[16]; i32 tn = 0;
    if (v == 0) tmp[tn++] = '0';
    while (v > 0 && tn < 14) { tmp[tn++] = (char)('0' + (v % 10)); v /= 10; }
    while (tn > 0 && m < 118) msg[m++] = tmp[--tn];
    const char *b = " bytes";
    while (*b && m < 124) msg[m++] = *b++;
    msg[m] = 0;
    ed_set_status(msg);
    return true;
}
static bool ed_load_file(const char *path) {
    vfs_node_t *n = vfs_lookup(path);
    if (!n || n->type != VFS_FILE) {
        ed_set_status("File not found");
        return false;
    }
    u32 size = (u32)n->size;
    if (size > ED_MAX_BYTES) {
        ed_set_status("File exceeds editor limit");
        return false;
    }
    if (!ed_reserve(size + 1)) {
        ed_set_status("Out of memory");
        return false;
    }
    if (size > 0) {
        int r = vfs_read(n, 0, ed_buf, size);
        if (r < 0) {
            ed_set_status("Read failed (checksum?)");
            return false;
        }
        ed_len = (u32)r;
    } else {
        ed_len = 0;
    }
    if (ed_buf) ed_buf[ed_len] = 0;
    ed_cur = 0;
    ed_scroll_line = 0;
    ed_scroll_col = 0;
    ed_want_col = -1;
    ed_dirty = false;
    ed_find_start = 0xffffffffu;
    ed_find_len = 0;
    ed_strcpy(ed_path, sizeof(ed_path), path);
    char msg[ED_MAX_PATH]; i32 m = 0;
    const char *s = "Opened ";
    while (*s && m < 116) msg[m++] = *s++;
    u32 i = 0;
    while (path[i] && m < 124) msg[m++] = path[i++];
    msg[m] = 0;
    ed_set_status(msg);
    return true;
}
static void ed_new_buffer(void) {
    ed_len = 0;
    ed_cur = 0;
    ed_scroll_line = 0;
    ed_scroll_col = 0;
    ed_want_col = -1;
    ed_dirty = false;
    ed_path[0] = 0;
    ed_find_start = 0xffffffffu;
    ed_find_len = 0;
    ed_set_status("New buffer - Ctrl+S to save");
}
static void ed_open_path(const char *path) {
    if (!path || path[0] != '/' || ed_strlen(path) >= ED_MAX_PATH - 2) {
        ed_set_status("Invalid absolute path");
        return;
    }
    vfs_node_t *n = vfs_lookup(path);
    if (!n) {
        ed_set_status("Path not found");
        return;
    }
    if (n->type == VFS_DIR) {
        ed_strcpy(ed_dir, sizeof(ed_dir), path);
        ed_dir_scroll = 0;
        ed_dir_selected = -1;
        ed_refresh_dir();
        return;
    }
    if (n->type == VFS_FILE) {
        ed_load_file(path);
        /* Keep sidebar near the opened file's directory. */
        u32 slash = 0;
        for (u32 i = 0; path[i]; i++) if (path[i] == '/') slash = i;
        if (slash > 0) {
            u32 keep = slash;
            ed_copy((u8 *)ed_dir, (const u8 *)path, keep);
            ed_dir[keep] = 0;
        }
        ed_refresh_dir();
    }
}
static void ed_refresh_dir(void) {
    ed_entry_count = 0;
    vfs_node_t *d = vfs_lookup(ed_dir);
    if (!d || d->type != VFS_DIR) {
        ed_strcpy(ed_dir, sizeof(ed_dir), "/");
        d = vfs_lookup("/");
    }
    if (!d) return;
    for (u32 i = 0; i < ED_MAX_DIR; i++) {
        char name[ED_MAX_NAME];
        u32 type = 0;
        if (vfs_readdir(d, i, name, ED_MAX_NAME, &type) <= 0) break;
        ed_entries[ed_entry_count].type = type;
        ed_entries[ed_entry_count].size = 0;
        ed_strcpy(ed_entries[ed_entry_count].name, ED_MAX_NAME, name);
        if (type == VFS_FILE) {
            char full[ED_MAX_PATH];
            ed_join(full, sizeof(full), ed_dir, name);
            vfs_node_t *f = vfs_lookup(full);
            if (f) ed_entries[ed_entry_count].size = f->size;
        }
        ed_entry_count++;
    }
    /* Insertion sort: directories first, then case-insensitive name order. */
    for (u32 i = 1; i < ed_entry_count; i++) {
        ed_entry_t key = ed_entries[i];
        u32 j = i;
        while (j > 0) {
            ed_entry_t *a = &ed_entries[j - 1];
            bool a_dir = (a->type == VFS_DIR);
            bool k_dir = (key.type == VFS_DIR);
            u32 cmp_len = ed_strlen(a->name);
            u32 kn_len = ed_strlen(key.name);
            if (kn_len < cmp_len) cmp_len = kn_len;
            i32 cmp = 0;
            for (u32 c = 0; c < cmp_len && cmp == 0; c++) {
                char ca = a->name[c], ck = key.name[c];
                if (ca >= 'A' && ca <= 'Z') ca += 32;
                if (ck >= 'A' && ck <= 'Z') ck += 32;
                cmp = (i32)(u8)ca - (i32)(u8)ck;
            }
            if (cmp == 0) cmp = (i32)cmp_len - (i32)kn_len;
            bool greater = (a_dir != k_dir) ? (!a_dir && k_dir) : (cmp > 0);
            if (!greater) break;
            ed_entries[j] = ed_entries[j - 1];
            j--;
        }
        ed_entries[j] = key;
    }
}
static void ed_dir_up(void) {
    u32 len = ed_strlen(ed_dir);
    while (len > 1 && ed_dir[len - 1] == '/') len--;
    while (len > 1 && ed_dir[len - 1] != '/') len--;
    if (len <= 1) len = 1;
    ed_dir[len] = 0;
    ed_dir_scroll = 0;
    ed_dir_selected = -1;
}

/* ---- Workspace seeding (real QNU desktop API example) ---- */
static const char ED_STARTER[] =
    "/* QNU Desktop - view template\n"
    " * Copy into kernel/gui/ and add to Makefile COMMON_C_SRCS (automatic).\n"
    " * Then declare VIEW_APP in gui.c and call your draw_app(win) from gui_tick().\n"
    " */\n"
    "#include <qnu/gui.h>\n"
    "#include <qnu/gfx.h>\n"
    "\n"
    "void draw_my_app(i32 x, i32 y, i32 w, i32 h) {\n"
    "    gfx_fill_rounded_rect(x, y, w, h, 12, 0xFF181A20u);\n"
    "    gfx_stroke_rounded_rect(x, y, w, h, 12, 0x1FFFFFFFu);\n"
    "    gui_draw_text(x + 24, y + 24, \"Merhaba QNU!\", 0xFFF3F4F6u, 2);\n"
    "    gui_draw_text(x + 24, y + 64, \"Write your desktop app here.\", 0xFF9296A3u, 1);\n"
    "}\n";

static void ed_seed_workspace(void) {
    if (!vfs_lookup("/Desktop")) vfs_mkdir("/Desktop");
    if (!vfs_lookup("/Desktop/app_template.c")) {
        vfs_node_t *n = vfs_create("/Desktop/app_template.c", VFS_FILE);
        if (n) vfs_write(n, 0, ED_STARTER, sizeof(ED_STARTER) - 1);
    }
    ed_strcpy(ed_dir, sizeof(ed_dir), "/Desktop");
}

/* ---- Syntax highlighting ---- */
static bool ed_keyword(const char *s, u32 n) {
    static const char *kws[] = {
        "if", "else", "for", "while", "do", "switch", "case", "default", "break",
        "continue", "return", "goto", "sizeof", "typedef", "struct", "union", "enum",
        "const", "static", "extern", "volatile", "inline", "void", "int", "char",
        "short", "long", "signed", "unsigned", "float", "double", "bool", "true",
        "false", "null", "NULL", "fn", "pub", "let", "mut", "match", "impl", "use",
        "mod", "crate", "unsafe", "import", "export", "comptime", "var", "defer",
        "errdefer", "try", "catch", "and", "or", "orelse", "while", "asm", "volatile"
    };
    for (u32 i = 0; i < sizeof(kws) / sizeof(kws[0]); i++) {
        u32 len = ed_strlen(kws[i]);
        if (len == n && ed_strncmp(s, kws[i], n)) return true;
    }
    return false;
}
static bool ed_type_name(const char *s, u32 n) {
    static const char *tys[] = {
        "u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "usize", "isize",
        "size_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t", "int8_t", "int16_t",
        "int32_t", "int64_t", "argb", "string", "str"
    };
    for (u32 i = 0; i < sizeof(tys) / sizeof(tys[0]); i++) {
        u32 len = ed_strlen(tys[i]);
        if (len == n && ed_strncmp(s, tys[i], n)) return true;
    }
    return false;
}
static bool ed_ident_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
static bool ed_ident_char(char c) {
    return ed_ident_start(c) || (c >= '0' && c <= '9');
}
/* ---- Prompt overlay ---- */
static void ed_open_prompt(ed_prompt_t mode) {
    ed_prompt = mode;
    ed_prompt_len = 0;
    ed_prompt_buf[0] = 0;
    ed_prompt_fresh_default = false;
    if (mode == PROMPT_SAVEAS) {
        ed_strcpy(ed_prompt_buf, sizeof(ed_prompt_buf),
                  ed_path[0] ? ed_path : "/Desktop/untitled.c");
        ed_prompt_len = ed_strlen(ed_prompt_buf);
        ed_prompt_fresh_default = true;
    } else if (mode == PROMPT_FIND && ed_find_qlen > 0) {
        ed_strcpy(ed_prompt_buf, sizeof(ed_prompt_buf), ed_find_query);
        ed_prompt_len = ed_find_qlen;
        ed_prompt_fresh_default = true;
    }
}
static void ed_submit_prompt(void) {
    ed_prompt_buf[ed_prompt_len] = 0;
    ed_prompt_t mode = ed_prompt;
    ed_prompt = PROMPT_NONE;
    ed_prompt_fresh_default = false;
    if (mode == PROMPT_OPEN) {
        if (ed_prompt_len > 0) ed_open_path(ed_prompt_buf);
    } else if (mode == PROMPT_SAVEAS) {
        if (ed_prompt_len > 0) ed_write_file(ed_prompt_buf);
    } else if (mode == PROMPT_FIND) {
        if (ed_prompt_len > 0) {
            ed_strcpy(ed_find_query, sizeof(ed_find_query), ed_prompt_buf);
            ed_find_qlen = ed_strlen(ed_find_query);
            ed_find_next();
        }
    }
}
static void ed_prompt_key(u32 k) {
    if (k == 27) { ed_prompt = PROMPT_NONE; ed_prompt_fresh_default = false; return; }
    if (k == '\n' || k == '\r') { ed_submit_prompt(); return; }
    if (ed_prompt_fresh_default) {
        ed_prompt_len = 0;
        ed_prompt_buf[0] = 0;
        ed_prompt_fresh_default = false;
    }
    if ((k == 8 || k == 127) && ed_prompt_len > 0) {
        ed_prompt_buf[--ed_prompt_len] = 0;
        return;
    }
    if (k >= 32 && k < 127 && ed_prompt_len + 1 < sizeof(ed_prompt_buf) - 1) {
        ed_prompt_buf[ed_prompt_len++] = (char)k;
        ed_prompt_buf[ed_prompt_len] = 0;
    }
}

/* ---- Public input handling ---- */
bool gui_editor_key(u32 k) {
    if (k == 0) return false;
    if (ed_prompt != PROMPT_NONE) {
        ed_prompt_key(k);
        return true;
    }
    if (k == 0x13) { /* Ctrl+S */
        if (ed_path[0]) ed_write_file(ed_path);
        else ed_open_prompt(PROMPT_SAVEAS);
        return true;
    }
    if (k == 0x0F) { ed_open_prompt(PROMPT_OPEN); return true; } /* Ctrl+O */
    if (k == 0x0E) { ed_new_buffer(); return true; }             /* Ctrl+N */
    if (k == 0x06) { ed_open_prompt(PROMPT_FIND); return true; } /* Ctrl+F */
    if (k == 0x0B) { ed_kill_line(); return true; }              /* Ctrl+K */
    if (k == 0x09 || k == '\t') { ed_tab(); return true; }
    if (k == '\n' || k == '\r') { ed_enter(); return true; }
    if (k == 8 || k == 127) { ed_backspace(); return true; }
    if (k == 27) {
        if (ed_prompt != PROMPT_NONE) { ed_prompt = PROMPT_NONE; return true; }
        return false; /* Escape with no prompt returns to desktop via compositor */
    }
    if (k == QNU_KEY_LEFT) { ed_move_left(); return true; }
    if (k == QNU_KEY_RIGHT) { ed_move_right(); return true; }
    if (k == QNU_KEY_UP) { ed_vertical_move(-1); return true; }
    if (k == QNU_KEY_DOWN) { ed_vertical_move(1); return true; }
    if (k == QNU_KEY_HOME) { ed_move_home(); return true; }
    if (k == QNU_KEY_END) { ed_move_end(); return true; }
    if (k == QNU_KEY_PGUP) { ed_vertical_move(-20); return true; }
    if (k == QNU_KEY_PGDN) { ed_vertical_move(20); return true; }
    if (k == QNU_KEY_DEL) { ed_delete_forward(); return true; }
    if (k >= 32 && k < 0x110000u) {
        u8 enc[4];
        u32 n = ed_utf8_encode(k, enc);
        ed_insert(ed_cur, enc, n);
        ed_want_col = -1;
        return true;
    }
    return true;
}

/* ---- Rendering ---- */
static void ed_button(i32 x, i32 y, i32 w, i32 h, const char *label,
                      ed_rect_t *hit, u32 active_col) {
    bool hov = ed_pt(x, y, w, h, ed_ctx.mx, ed_ctx.my);
    if (hit) { hit->x = x; hit->y = y; hit->w = w; hit->h = h; }
    gfx_fill_rounded_rect(x, y, w, h, 6,
                          active_col ? active_col : (hov ? ed_ctx.elev_hov : ed_ctx.elev));
    gui_draw_text_center(x + w / 2, y + (h - 16) / 2, label,
                         active_col ? ed_ctx.bg : (hov ? ed_ctx.accent : ed_ctx.text), 1);
}
static void ed_draw_toolbar(i32 x, i32 y, i32 w) {
    gfx_fill_rounded_rect(x, y, w, ED_TOOLBAR_H, 12, ed_ctx.bg_sec);
    gfx_fill_rect_alpha(x, y + ED_TOOLBAR_H - 12, w, 12, ed_ctx.bg_sec);
    gfx_fill_rect_alpha(x, y + ED_TOOLBAR_H - 1, w, 1, ed_ctx.border);

    i32 bx = x + 52;
    ed_button(bx, y + 8, 54, 28, "New", &r_new, 0);
    ed_button(bx + 62, y + 8, 54, 28, "Open", &r_open, 0);
    ed_button(bx + 124, y + 8, 54, 28, "Save", &r_save, ed_dirty ? ed_ctx.accent : 0);
    ed_button(bx + 186, y + 8, 54, 28, "Find", &r_find, 0);

    /* Current filename (right-aligned, tail-visible if long). */
    const char *name = ed_path[0] ? ed_path : "Untitled";
    u32 len = ed_strlen(name);
    const char *shown = name;
    if (len > 28) shown = name + (len - 28);
    i32 tw = gui_text_width(shown, 1);
    gui_draw_text(x + w - tw - 14, y + 14, shown, ed_dirty ? ed_ctx.warn : ed_ctx.muted, 1);
    if (ed_dirty) {
        gfx_fill_circle(x + w - tw - 22, y + 21, 3, ed_ctx.warn);
    }
}
static void ed_draw_sidebar(i32 x, i32 y, i32 w, i32 h) {
    gfx_fill_rounded_rect(x, y, w, h, 12, ed_ctx.bg);
    gfx_fill_rect_alpha(x + w - 12, y, 12, h, ed_ctx.bg);
    gfx_fill_rect_alpha(x + w - 1, y, 1, h, ed_ctx.border);

    /* Directory header + Up button */
    i32 hy = y + 8;
    ed_button(x + w - 38, hy, 30, 26, "^", &r_up, 0);
    const char *d = ed_dir;
    u32 dl = ed_strlen(d);
    if (dl > 22) d = d + (dl - 22);
    gui_draw_text(x + 10, hy + 5, d, ed_ctx.accent, 1);
    gfx_fill_rect_alpha(x, hy + 34, w, 1, ed_ctx.border);

    i32 list_y = hy + 40;
    i32 list_h = h - 40 - 34 - 30;
    i32 row_h = 26;
    i32 rows = list_h / row_h; if (rows < 1) rows = 1;
    i32 max_scroll = (i32)ed_entry_count - rows;
    if (max_scroll < 0) max_scroll = 0;
    ed_dir_scroll = (u32)ed_clamp((i32)ed_dir_scroll, 0, max_scroll);

    /* Sidebar scrollbar */
    r_sidebar_sb = (ed_rect_t){ x + w - 8, list_y, 6, rows * row_h };
    gfx_fill_rounded_rect(r_sidebar_sb.x, r_sidebar_sb.y, 6, r_sidebar_sb.h, 3, ed_ctx.bg_sec);
    if (max_scroll > 0) {
        i32 thumb = (r_sidebar_sb.h * rows) / (i32)ed_entry_count;
        if (thumb < 18) thumb = 18;
        i32 ty = r_sidebar_sb.y + ((r_sidebar_sb.h - thumb) * (i32)ed_dir_scroll) / max_scroll;
        gfx_fill_rounded_rect(r_sidebar_sb.x, ty, 6, thumb, 3, ed_ctx.accent);
        if (ed_ctx.left_pressed && ed_pt(r_sidebar_sb.x - 6, r_sidebar_sb.y, 18, r_sidebar_sb.h, ed_ctx.mx, ed_ctx.my))
            ed_dir_dragging = true;
    }
    if (ed_ctx.left_released) ed_dir_dragging = false;
    if (ed_dir_dragging && max_scroll > 0) {
        i32 thumb = (r_sidebar_sb.h * rows) / (i32)ed_entry_count;
        if (thumb < 18) thumb = 18;
        ed_dir_scroll = (u32)ed_clamp(((ed_ctx.my - r_sidebar_sb.y) * max_scroll) /
                                      (r_sidebar_sb.h - thumb > 0 ? r_sidebar_sb.h - thumb : 1),
                                      0, max_scroll);
    }

    for (i32 i = 0; i < rows; i++) {
        u32 idx = (u32)i + ed_dir_scroll;
        if (idx >= ed_entry_count) break;
        const ed_entry_t *e = &ed_entries[idx];
        i32 ry = list_y + i * row_h;
        ed_rect_t rr = { x + 6, ry, w - 20, row_h - 2 };
        bool hov = ed_pt(rr.x, rr.y, rr.w, rr.h, ed_ctx.mx, ed_ctx.my);
        bool sel = (ed_dir_selected == (i32)idx);
        if (sel) gfx_fill_rounded_rect(rr.x, rr.y, rr.w, rr.h, 5, ed_ctx.accent_soft);
        else if (hov) gfx_fill_rounded_rect(rr.x, rr.y, rr.w, rr.h, 5, ed_ctx.elev);
        if (hov && ed_ctx.left_pressed) {
            ed_dir_selected = (i32)idx;
            char full[ED_MAX_PATH];
            ed_join(full, sizeof(full), ed_dir, e->name);
            if (e->type == VFS_DIR) {
                ed_strcpy(ed_dir, sizeof(ed_dir), full);
                ed_dir_scroll = 0;
                ed_dir_selected = -1;
                ed_refresh_dir();
            } else {
                ed_load_file(full);
            }
        }
        const char *nm = e->name;
        u32 nlen = ed_strlen(nm);
        if (nlen > 20) nm = nm + (nlen - 20);
        gui_draw_text(rr.x + 8, rr.y + 5, nm,
                      sel ? ed_ctx.accent : (e->type == VFS_DIR ? ed_ctx.accent : ed_ctx.text), 1);
        if (e->type == VFS_DIR) {
            gui_draw_text(rr.x + rr.w - 12, rr.y + 5, "/", ed_ctx.accent, 1);
        }
    }
    char cnt[32]; i32 cp = 0;
    const char *s = "Files: ";
    while (*s && cp < 24) cnt[cp++] = *s++;
    u32 v = ed_entry_count; char tmp[10]; i32 tn = 0;
    if (v == 0) tmp[tn++] = '0';
    while (v > 0 && tn < 8) { tmp[tn++] = (char)('0' + (v % 10)); v /= 10; }
    while (tn > 0 && cp < 30) cnt[cp++] = tmp[--tn];
    cnt[cp] = 0;
    gui_draw_text(x + 10, y + h - 24, cnt, ed_ctx.muted, 1);
}
static void ed_draw_code_line(i32 x, i32 y, u32 from, u32 to, bool *block_comment,
                              i32 skip_cols, i32 max_cols, u32 match_from, u32 match_len) {
    i32 col = 0;
    i32 drawn = 0;
    bool in_string = false;
    char str_delim = 0;
    bool preproc = false;
    u32 i = from;
    while (i < to && drawn < max_cols) {
        u32 n = ed_utf8_len(ed_buf + i, to - i);
        if (n == 0) n = 1;
        char c = (char)ed_buf[i];
        i32 step = (c == '\t') ? (ED_TAB_SPACES - (col % ED_TAB_SPACES)) : 1;

        u32 color;
        if (*block_comment) {
            color = ed_ctx.muted;
            if (c == '*' && i + 1 < to && ed_buf[i + 1] == '/') {
                *block_comment = false;
            }
        } else if (in_string) {
            color = ed_ctx.ok;
            if (c == '\\' && i + 1 < to) { /* skip next char escaping */
                if (col >= skip_cols && drawn < max_cols) {
                    gui_draw_char_cp(x + drawn * ED_CHAR_W, y, (u32)(u8)c, color, 1);
                }
                drawn += step; col += step; i += n;
                if (i < to) {
                    u32 en = ed_utf8_len(ed_buf + i, to - i);
                    if (col >= skip_cols && drawn < max_cols)
                        gui_draw_char_cp(x + drawn * ED_CHAR_W, y, ed_utf8_cp(ed_buf + i, to - i), color, 1);
                    drawn++; col++; i += en ? en : 1;
                }
                continue;
            }
            if (c == str_delim) in_string = false;
        } else if (c == '/' && i + 1 < to && ed_buf[i + 1] == '/') {
            preproc = false;
            color = ed_ctx.muted;
            /* Rest of line is a line comment. */
            for (u32 j = i; j < to && drawn < max_cols; ) {
                u32 jn = ed_utf8_len(ed_buf + j, to - j);
                if (jn == 0) jn = 1;
                i32 jstep = (ed_buf[j] == '\t') ? (ED_TAB_SPACES - (col % ED_TAB_SPACES)) : 1;
                if (col >= skip_cols) {
                    if (match_len > 0 && j >= match_from && j < match_from + match_len)
                        gfx_fill_rect_alpha(x + drawn * ED_CHAR_W, y, jstep * ED_CHAR_W, ED_LINE_H, 0x33A5B4FCu);
                    gui_draw_char_cp(x + drawn * ED_CHAR_W, y, ed_utf8_cp(ed_buf + j, to - j), ed_ctx.muted, 1);
                }
                drawn += jstep; col += jstep;
                j += jn;
            }
            return;
        } else if (c == '/' && i + 1 < to && ed_buf[i + 1] == '*') {
            *block_comment = true;
            color = ed_ctx.muted;
        } else if (col == 0 && (c == '#' || (c == ' ' && i + 1 < to && ed_buf[i + 1] == '#'))) {
            preproc = true;
            color = ed_ctx.accent;
        } else if (preproc) {
            color = ed_ctx.accent;
        } else if (c == '"' || c == '\'') {
            in_string = true;
            str_delim = c;
            color = ed_ctx.ok;
        } else if (c >= '0' && c <= '9') {
            color = ed_ctx.warn;
        } else if (ed_ident_start(c)) {
            u32 j = i + 1;
            while (j < to && ed_ident_char((char)ed_buf[j])) j++;
            u32 nlen = j - i;
            color = ed_keyword((const char *)ed_buf + i, nlen) ? ed_ctx.accent :
                    (ed_type_name((const char *)ed_buf + i, nlen) ? ed_ctx.accent2 : ed_ctx.text);
            if (j > i + 1 && i + 1 < to) {
                /* Draw identifier as a run. */
                for (u32 q = i; q < j && drawn < max_cols; ) {
                    u32 qn = ed_utf8_len(ed_buf + q, to - q);
                    if (qn == 0) qn = 1;
                    if (col >= skip_cols) {
                        if (match_len > 0 && q >= match_from && q < match_from + match_len)
                            gfx_fill_rect_alpha(x + drawn * ED_CHAR_W, y, ED_CHAR_W, ED_LINE_H, 0x33A5B4FCu);
                        gui_draw_char_cp(x + drawn * ED_CHAR_W, y, (u32)(u8)ed_buf[q], color, 1);
                    }
                    drawn++; col += 1; q += qn;
                }
                i = j;
                continue;
            }
        } else {
            color = ed_ctx.muted;
        }
        if (col >= skip_cols) {
            if (match_len > 0 && i >= match_from && i < match_from + match_len)
                gfx_fill_rect_alpha(x + drawn * ED_CHAR_W, y, step * ED_CHAR_W, ED_LINE_H, 0x33A5B4FCu);
            gui_draw_char_cp(x + drawn * ED_CHAR_W, y, ed_utf8_cp(ed_buf + i, to - i), color, 1);
        }
        drawn += step;
        col += step;
        i += n;
    }
}

static void ed_draw_prompt(i32 x, i32 y, i32 w, i32 h) {
    gfx_fill_rect_alpha(x, y, w, h, 0x99101114u);
    i32 pw = w - 120; if (pw > 520) pw = 520; if (pw < 260) pw = 260;
    i32 ph = 156;
    i32 px = x + (w - pw) / 2, py = y + (h - ph) / 2;
    gfx_fill_rounded_rect(px, py, pw, ph, 14, ed_ctx.bg_sec);
    gfx_stroke_rounded_rect(px, py, pw, ph, 14, ed_ctx.border_hi);

    const char *title = (ed_prompt == PROMPT_OPEN) ? "Open File" :
                        (ed_prompt == PROMPT_SAVEAS) ? "Save As" : "Find in Buffer";
    gui_draw_text(px + 18, py + 18, title, ed_ctx.text, 2);
    const char *hint = (ed_prompt == PROMPT_OPEN) ? "Absolute VFS path (e.g. /Desktop/app_template.c)" :
                       (ed_prompt == PROMPT_SAVEAS) ? "Directory is created automatically if missing" :
                                                      "Case-insensitive search, Enter for next match";
    gui_draw_text(px + 18, py + 48, hint, ed_ctx.muted, 1);

    i32 fw = pw - 36;
    gfx_fill_rounded_rect(px + 18, py + 72, fw, 36, 8, ed_ctx.bg);
    gfx_stroke_rounded_rect(px + 18, py + 72, fw, 36, 8, ed_ctx.accent);
    const char *txt = ed_prompt_len ? ed_prompt_buf :
                      (ed_prompt == PROMPT_FIND && ed_find_qlen ? ed_find_query : "");
    gui_draw_text(px + 28, py + 82, txt, ed_ctx.text, 1);
    if ((pit_get_ticks() / 35) % 2 == 0) {
        i32 cw = gui_text_width(txt, 1);
        gfx_fill_rect_alpha(px + 29 + cw, py + 79, 7, 16, ed_ctx.accent);
    }
    ed_button(px + pw - 126, py + 116, 100, 30, "Cancel", &r_prompt_cancel, 0);
    ed_button(px + pw - 234, py + 116, 100, 30, "OK", &r_prompt_ok, ed_ctx.accent);
    gui_draw_text(px + 18, py + 124, "Enter: OK   Esc: Cancel", ed_ctx.muted, 1);

    if (ed_ctx.left_pressed) {
        if (ed_pt(r_prompt_ok.x, r_prompt_ok.y, r_prompt_ok.w, r_prompt_ok.h, ed_ctx.mx, ed_ctx.my))
            ed_submit_prompt();
        else if (ed_pt(r_prompt_cancel.x, r_prompt_cancel.y, r_prompt_cancel.w, r_prompt_cancel.h, ed_ctx.mx, ed_ctx.my))
            ed_prompt = PROMPT_NONE;
    }
}
static void ed_draw_status(i32 x, i32 y, i32 w, i32 h) {
    gfx_fill_rect_alpha(x, y, w, h, ed_ctx.bg_sec);
    gfx_fill_rect_alpha(x, y, w, 1, ed_ctx.border);
    char line[128]; i32 p = 0;
    const char *path = ed_path[0] ? ed_path : "Untitled";
    u32 plen = ed_strlen(path);
    if (plen > 44) path += plen - 44;
    while (*path && p < 90) line[p++] = *path++;
    if (ed_dirty && p < 92) line[p++] = '*';
    if (p < 94) line[p++] = ' ';
    if (p < 96) line[p++] = '|';
    if (p < 98) line[p++] = ' ';
    u32 ln = ed_line_index(ed_cur) + 1, col = (u32)ed_cursor_col() + 1;
    char num[16]; i32 n = 0;
    if (ln == 0) num[n++] = '0';
    while (ln > 0 && n < 14) { num[n++] = (char)('0' + (ln % 10)); ln /= 10; }
    while (n > 0 && p < 106) line[p++] = num[--n];
    if (p < 108) line[p++] = ':';
    n = 0;
    if (col == 0) num[n++] = '0';
    while (col > 0 && n < 14) { num[n++] = (char)('0' + (col % 10)); col /= 10; }
    while (n > 0 && p < 116) line[p++] = num[--n];
    line[p] = 0;
    gui_draw_text(x + 10, y + 4, line, ed_dirty ? ed_ctx.warn : ed_ctx.muted, 1);

    char info[128]; i32 ip = 0;
    const char *s1 = "Lines ";
    while (*s1 && ip < 20) info[ip++] = *s1++;
    u32 lc = ed_line_count(); n = 0;
    if (lc == 0) num[n++] = '0';
    while (lc > 0 && n < 14) { num[n++] = (char)('0' + (lc % 10)); lc /= 10; }
    while (n > 0 && ip < 26) info[ip++] = num[--n];
    const char *s2 = "  Bytes ";
    while (*s2 && ip < 38) info[ip++] = *s2++;
    u32 bl = ed_len; n = 0;
    if (bl == 0) num[n++] = '0';
    while (bl > 0 && n < 14) { num[n++] = (char)('0' + (bl % 10)); bl /= 10; }
    while (n > 0 && ip < 50) info[ip++] = num[--n];
    const char *s3 = "  Ctrl+S save  Ctrl+O open  Ctrl+F find";
    while (*s3 && ip < 92) info[ip++] = *s3++;
    info[ip] = 0;
    i32 iw = gui_text_width(info, 1);
    gui_draw_text(x + w - iw - 10, y + 4, info, ed_ctx.muted, 1);
}

void gui_editor_render(i32 x, i32 y, i32 w, i32 h, const gui_editor_ctx_t *ctx) {
    if (!ctx) return;
    ed_ctx = *ctx;
    if (!ed_initialized) gui_editor_init();
    ed_clear_rect();

    gfx_fill_rounded_rect(x, y, w, h, 12, ed_ctx.bg);
    gfx_stroke_rounded_rect(x, y, w, h, 12, ed_ctx.border);
    ed_draw_toolbar(x, y, w);

    i32 body_y = y + ED_TOOLBAR_H;
    i32 body_h = h - ED_TOOLBAR_H;
    ed_draw_sidebar(x, body_y, ED_SIDEBAR_W, body_h);

    i32 tx = x + ED_SIDEBAR_W;
    i32 tw = w - ED_SIDEBAR_W;
    i32 text_h = body_h - ED_STATUS_H;
    i32 gx = tx + ED_GUTTER_W;
    i32 gw = tw - ED_GUTTER_W - 14;
    i32 view_lines = text_h / ED_LINE_H; if (view_lines < 1) view_lines = 1;
    i32 view_cols = gw / ED_CHAR_W; if (view_cols < 1) view_cols = 1;
    u32 total_lines = ed_line_count();
    i32 max_line = (i32)total_lines - view_lines; if (max_line < 0) max_line = 0;
    ed_scroll_line = (u32)ed_clamp((i32)ed_scroll_line, 0, max_line);
    ed_ensure_visible(view_lines, view_cols);

    /* Gutter + active line highlight */
    u32 cur_line = ed_line_index(ed_cur);
    for (i32 r = 0; r < view_lines; r++) {
        u32 idx = ed_scroll_line + (u32)r;
        i32 ly = body_y + r * ED_LINE_H;
        if (idx >= total_lines) break;
        if (idx == cur_line) {
            gfx_fill_rect_alpha(tx, ly, tw, ED_LINE_H, ed_ctx.elev_hov);
            gfx_fill_rect_alpha(tx, ly, 3, ED_LINE_H, ed_ctx.accent);
        }
        char num[12]; i32 np = 0;
        u32 v = idx + 1; char tmp[10]; i32 tn = 0;
        while (v > 0 && tn < 9) { tmp[tn++] = (char)('0' + (v % 10)); v /= 10; }
        while (tn > 0 && np < 10) num[np++] = tmp[--tn];
        num[np] = 0;
        i32 nw = gui_text_width(num, 1);
        gui_draw_text(tx + ED_GUTTER_W - nw - 10, ly, num,
                      idx == cur_line ? ed_ctx.accent : ed_ctx.muted, 1);
    }
    gfx_fill_rect_alpha(tx + ED_GUTTER_W - 1, body_y, 1, text_h, ed_ctx.border);

    /* Longest visible line for horizontal scrollbar */
    i32 longest = 0;
    for (i32 r = 0; r < view_lines; r++) {
        u32 idx = ed_scroll_line + (u32)r;
        if (idx >= total_lines) break;
        u32 s = ed_offset_of_line(idx), e = ed_line_end(s);
        i32 cw = ed_visual_width(s, e);
        if (cw > longest) longest = cw;
    }
    i32 max_col = longest - view_cols; if (max_col < 0) max_col = 0;
    ed_scroll_col = ed_clamp(ed_scroll_col, 0, max_col);

    /* Render visible code lines with block-comment continuity from top of file. */
    bool block_comment = false;
    u32 first_visible = ed_offset_of_line(ed_scroll_line);
    for (u32 i = 0; i < first_visible && i < ed_len; i++) {
        if (ed_buf[i] == '\n') {
            u32 ls = i + 1, le = ed_line_end(ls);
            /* Track block-comment state across preceding lines. */
            for (u32 j = ls; j + 1 < le; j++) {
                if (!block_comment && ed_buf[j] == '/' && ed_buf[j + 1] == '*') { block_comment = true; j++; }
                else if (block_comment && ed_buf[j] == '*' && ed_buf[j + 1] == '/') { block_comment = false; j++; }
            }
        }
    }
    for (i32 r = 0; r < view_lines; r++) {
        u32 idx = ed_scroll_line + (u32)r;
        if (idx >= total_lines) break;
        u32 s = ed_offset_of_line(idx), e = ed_line_end(s);
        i32 ly = body_y + r * ED_LINE_H;
        u32 mf = (ed_find_len > 0 && ed_find_start >= s && ed_find_start < e) ? ed_find_start : 0xffffffffu;
        ed_draw_code_line(gx, ly, s, e, &block_comment, ed_scroll_col, view_cols, mf, ed_find_len);
    }

    /* Blinking caret */
    if ((ed_ctx.left_down || (pit_get_ticks() - ed_last_edit) < 120 || (pit_get_ticks() / 35) % 2 == 0)
        && cur_line >= ed_scroll_line && cur_line < ed_scroll_line + (u32)view_lines) {
        i32 col = ed_cursor_col() - ed_scroll_col;
        i32 cy = body_y + (i32)(cur_line - ed_scroll_line) * ED_LINE_H;
        if (col >= 0 && col < view_cols) {
            u32 cw8 = 8;
            if (ed_cur < ed_len && ed_buf[ed_cur] != '\n') {
                u32 cl = ed_utf8_len(ed_buf + ed_cur, ed_len - ed_cur);
                if (cl > 1) cw8 = 8 * (i32)cl;
            }
            gfx_fill_rect_alpha(gx + col * ED_CHAR_W, cy + 1, cw8, 14, ed_ctx.accent);
        }
    }

    /* Vertical scrollbar */
    r_text_sb = (ed_rect_t){ x + w - 10, body_y, 6, text_h };
    gfx_fill_rounded_rect(r_text_sb.x, r_text_sb.y, 6, r_text_sb.h, 3, ed_ctx.bg_sec);
    if (max_line > 0) {
        i32 thumb = (r_text_sb.h * view_lines) / (i32)total_lines;
        if (thumb < 24) thumb = 24;
        i32 ty = r_text_sb.y + ((r_text_sb.h - thumb) * (i32)ed_scroll_line) / max_line;
        gfx_fill_rounded_rect(r_text_sb.x, ty, 6, thumb, 3, ed_ctx.accent);
        if (ed_ctx.left_pressed && ed_pt(r_text_sb.x - 8, r_text_sb.y, 22, r_text_sb.h, ed_ctx.mx, ed_ctx.my))
            ed_v_dragging = true;
    }
    if (ed_ctx.left_released) { ed_v_dragging = false; ed_h_dragging = false; }
    if (ed_v_dragging && max_line > 0) {
        i32 thumb = (r_text_sb.h * view_lines) / (i32)total_lines;
        if (thumb < 24) thumb = 24;
        i32 denom = r_text_sb.h - thumb > 0 ? r_text_sb.h - thumb : 1;
        ed_scroll_line = (u32)ed_clamp(((ed_ctx.my - r_text_sb.y) * max_line) / denom, 0, max_line);
    }

    /* Horizontal scrollbar (only when a line exceeds the viewport) */
    if (max_col > 0) {
        r_h_sb = (ed_rect_t){ gx, body_y + text_h - 8, gw, 6 };
        gfx_fill_rounded_rect(r_h_sb.x, r_h_sb.y, r_h_sb.w, 6, 3, ed_ctx.bg_sec);
        i32 thumb = (r_h_sb.w * view_cols) / (longest > 0 ? longest : 1);
        if (thumb < 24) thumb = 24;
        i32 hx = r_h_sb.x + ((r_h_sb.w - thumb) * ed_scroll_col) / max_col;
        gfx_fill_rounded_rect(hx, r_h_sb.y, thumb, 6, 3, ed_ctx.accent);
        if (ed_ctx.left_pressed && ed_pt(r_h_sb.x, r_h_sb.y - 8, r_h_sb.w, 22, ed_ctx.mx, ed_ctx.my))
            ed_h_dragging = true;
        if (ed_h_dragging) {
            i32 denom = r_h_sb.w - thumb > 0 ? r_h_sb.w - thumb : 1;
            ed_scroll_col = ed_clamp(((ed_ctx.mx - r_h_sb.x) * max_col) / denom, 0, max_col);
        }
    }

    /* Pointer placement in code area */
    if (ed_ctx.left_pressed && ed_pt(gx, body_y, gw, text_h, ed_ctx.mx, ed_ctx.my)) {
        i32 r = (ed_ctx.my - body_y) / ED_LINE_H;
        i32 c = (ed_ctx.mx - gx) / ED_CHAR_W + ed_scroll_col;
        u32 idx = ed_scroll_line + (u32)r;
        u32 s = ed_offset_of_line(idx), e = ed_line_end(s);
        ed_cur = ed_line_col_to_off(s, e, c);
        ed_want_col = -1;
        ed_find_start = 0xffffffffu;
        ed_find_len = 0;
    }

    ed_draw_status(tx, y + h - ED_STATUS_H, tw, ED_STATUS_H);

    /* Toolbar / sidebar button clicks */
    if (ed_ctx.left_pressed) {
        if (ed_pt(r_new.x, r_new.y, r_new.w, r_new.h, ed_ctx.mx, ed_ctx.my)) ed_new_buffer();
        else if (ed_pt(r_open.x, r_open.y, r_open.w, r_open.h, ed_ctx.mx, ed_ctx.my)) ed_open_prompt(PROMPT_OPEN);
        else if (ed_pt(r_save.x, r_save.y, r_save.w, r_save.h, ed_ctx.mx, ed_ctx.my)) {
            if (ed_path[0]) ed_write_file(ed_path); else ed_open_prompt(PROMPT_SAVEAS);
        } else if (ed_pt(r_find.x, r_find.y, r_find.w, r_find.h, ed_ctx.mx, ed_ctx.my)) ed_open_prompt(PROMPT_FIND);
        else if (ed_pt(r_up.x, r_up.y, r_up.w, r_up.h, ed_ctx.mx, ed_ctx.my)) ed_dir_up();
    }

    if (pit_get_ticks() < ed_status_until && ed_status[0]) {
        i32 sw = gui_text_width(ed_status, 1) + 24;
        i32 sx = x + (w - sw) / 2;
        i32 sy = y + h - ED_STATUS_H - 34;
        gfx_fill_rounded_rect(sx, sy, sw, 26, 7, ed_ctx.elev);
        gfx_stroke_rounded_rect(sx, sy, sw, 26, 7, ed_ctx.border_hi);
        gui_draw_text_center(x + w / 2, sy + 5, ed_status, ed_ctx.accent, 1);
    }
    if (ed_prompt != PROMPT_NONE) ed_draw_prompt(x, y, w, h);
}

/* ---- Public API ---- */
void gui_editor_init(void) {
    if (ed_initialized) return;
    ed_initialized = true;
    ed_seed_workspace();
    ed_refresh_dir();
    ed_set_status("QNU Editor ready - Ctrl+O open, Ctrl+S save");
}
const char *gui_editor_current_path(void) { return ed_path[0] ? ed_path : "Untitled"; }
u32 gui_editor_buffer_size(void) { return ed_len; }
bool gui_editor_is_dirty(void) { return ed_dirty; }
