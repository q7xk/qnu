#include <qnu/selftest.h>
#include <qnu/spinlock.h>
#include <qnu/mm.h>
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

int selftest_run_all(void) {
    int fails = 0;
    if (test_spinlock() < 0) { log_write("[TEST] spinlock: FAIL\n"); fails++; }
    else log_write("[TEST] spinlock: PASS\n");

    if (test_pmm_basic() < 0) { log_write("[TEST] pmm_basic: FAIL\n"); fails++; }
    else log_write("[TEST] pmm_basic: PASS\n");

    if (test_heap_basic() < 0) { log_write("[TEST] heap_basic: FAIL\n"); fails++; }
    else log_write("[TEST] heap_basic: PASS\n");

    return fails;
}
