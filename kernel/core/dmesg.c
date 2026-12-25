// kernel/core/dmesg.c: kernel ring buffer for log messages (dmesg_init, dmesg_putc, dmesg_write).
#include <qnu/dmesg.h>
#include <qnu/spinlock.h>
#include <qnu/log.h>

#define DMESG_BUF_SIZE 16384

static char ring[DMESG_BUF_SIZE];
static usize write_pos = 0;
static usize used_len = 0;
static spinlock_t dmesg_lock = SPINLOCK_INIT;

void dmesg_init(void) {
    spin_init(&dmesg_lock);
    write_pos = 0;
    used_len = 0;
    log_ok("dmesg ring buffer initialized");
}

void dmesg_putc(char c) {
    spin_lock(&dmesg_lock);
    ring[write_pos] = c;
    write_pos = (write_pos + 1) % DMESG_BUF_SIZE;
    if (used_len < DMESG_BUF_SIZE) {
        used_len++;
    }
    spin_unlock(&dmesg_lock);
}

void dmesg_write(const char *s, usize len) {
    if (!s || len == 0) return;
    spin_lock(&dmesg_lock);
    for (usize i = 0; i < len; i++) {
        ring[write_pos] = s[i];
        write_pos = (write_pos + 1) % DMESG_BUF_SIZE;
        if (used_len < DMESG_BUF_SIZE) {
            used_len++;
        }
    }
    spin_unlock(&dmesg_lock);
}

usize dmesg_read(char *out, usize max_len) {
    if (!out || max_len == 0) return 0;
    spin_lock(&dmesg_lock);
    usize n = used_len < max_len ? used_len : max_len;
    usize start = (write_pos + DMESG_BUF_SIZE - used_len) % DMESG_BUF_SIZE;
    for (usize i = 0; i < n; i++) {
        out[i] = ring[(start + i) % DMESG_BUF_SIZE];
    }
    spin_unlock(&dmesg_lock);
    return n;
}

usize dmesg_len(void) {
    spin_lock(&dmesg_lock);
    usize n = used_len;
    spin_unlock(&dmesg_lock);
    return n;
}
