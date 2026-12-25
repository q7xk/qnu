// kernel/include/qnu/uaccess.h: defines qnu_stac, user_range_write_ok, user_range_exec_ok.
#ifndef QNU_UACCESS_H
#define QNU_UACCESS_H
#include <qnu/types.h>
#include <qnu/mm.h>

/* Validates the range against the *current* page tables (present + user,
 * plus write/exec permission when required). */
bool qnu_user_range_ok(const void *p, u64 len, u64 need);

/* SMAP is not enabled (see arch_cpu_init), so AC management is a no-op. */
static inline void qnu_stac(void) { }
static inline void qnu_clac(void) { }

static inline bool user_range_ok(const void *p, u64 len) {
    return qnu_user_range_ok(p, len, VM_READ);
}
static inline bool user_range_write_ok(const void *p, u64 len) {
    return qnu_user_range_ok(p, len, VM_READ | VM_WRITE);
}
static inline bool user_range_exec_ok(const void *p, u64 len) {
    return qnu_user_range_ok(p, len, VM_READ | VM_EXEC);
}

static inline int copy_from_user(void *dst, const void *src, u64 len) {
    if (!user_range_ok(src, len)) return -1;
    qnu_stac();
    const u8 *s = (const u8 *)src; u8 *d = (u8 *)dst;
    for (u64 i = 0; i < len; i++) d[i] = s[i];
    qnu_clac();
    return 0;
}
static inline int copy_to_user(void *dst, const void *src, u64 len) {
    if (!user_range_write_ok(dst, len)) return -1;
    qnu_stac();
    const u8 *s = (const u8 *)src; u8 *d = (u8 *)dst;
    for (u64 i = 0; i < len; i++) d[i] = s[i];
    qnu_clac();
    return 0;
}
#endif
