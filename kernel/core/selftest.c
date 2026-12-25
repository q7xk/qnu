// kernel/core/selftest.c: in-kernel self-test harness (test_spinlock, test_pmm_basic, test_heap_basic).
#include <qnu/selftest.h>
#include <qnu/spinlock.h>
#include <qnu/mm.h>
#include <qnu/vfs.h>
#include <qnu/log.h>

static int test_spinlock(void) {
    spinlock_t lock = SPINLOCK_INIT;
    if (!spin_trylock(&lock)) return -1;
    if (spin_trylock(&lock)) return -1; /* must fail when already locked */
    spin_unlock(&lock);
    if (!spin_trylock(&lock)) return -1;
    spin_unlock(&lock);
    return 0;
}

static int test_pmm_basic(void) {
    void *p1 = pmm_alloc_page();
    void *p2 = pmm_alloc_page();
    if (!p1 || !p2 || p1 == p2) return -1;
    pmm_free_page(p1);
    pmm_free_page(p2);
    return 0;
}

static int test_heap_basic(void) {
    u8 *a = (u8 *)kmalloc(128);
    u8 *b = (u8 *)kmalloc(256);
    if (!a || !b || a == b) return -1;
    for (int i = 0; i < 128; i++) a[i] = (u8)i;
    for (int i = 0; i < 128; i++) {
        if (a[i] != (u8)i) return -1;
    }
    kfree(a);
    kfree(b);
    return 0;
}

static int test_vfs_ramfs(void) {
    vfs_node_t *n = vfs_create("/selftest.txt", VFS_FILE);
    if (!n) return -1;
    const char *msg = "QNU-VFS-OK";
    if (vfs_write(n, 0, msg, 10) != 10) return -1;
    char buf[16];
    if (vfs_read(n, 0, buf, 10) != 10) return -1;
    for (int i = 0; i < 10; i++) {
        if (buf[i] != msg[i]) return -1;
    }
    if (vfs_checksum(n) == 0) return -1;
    return 0;
}

int selftest_run_all(void) {
    int fails = 0;
    if (test_spinlock() < 0) { log_write("[TEST] spinlock: FAIL\n"); fails++; }
    else log_write("[TEST] spinlock: PASS\n");

    if (test_pmm_basic() < 0) { log_write("[TEST] pmm_basic: FAIL\n"); fails++; }
    else log_write("[TEST] pmm_basic: PASS\n");

    if (test_heap_basic() < 0) { log_write("[TEST] heap_basic: FAIL\n"); fails++; }
    else log_write("[TEST] heap_basic: PASS\n");

    if (test_vfs_ramfs() < 0) { log_write("[TEST] vfs_ramfs: FAIL\n"); fails++; }
    else log_write("[TEST] vfs_ramfs: PASS\n");

    return fails;
}
