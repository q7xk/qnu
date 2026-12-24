#include <qnu/random.h>
#include <qnu/spinlock.h>
#include <qnu/log.h>

extern u64 pit_get_ticks(void);

static u64 state[2] = { 0x9E3779B97F4A7C15ULL, 0xBF58476D1CE4E5B9ULL };
static spinlock_t rng_lock = SPINLOCK_INIT;
static bool has_rdrand = false;

static inline u64 read_tsc(void) {
    u32 lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((u64)hi << 32) | lo;
}

static bool cpu_check_rdrand(void) {
    u32 eax = 1, ebx = 0, ecx = 0, edx = 0;
    __asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx));
    return (ecx & (1u << 30)) != 0;
}

static bool hw_rdrand64(u64 *out) {
    if (!has_rdrand) return false;
    u8 ok = 0;
    __asm__ volatile("rdrand %0; setc %1" : "=r"(*out), "=qm"(ok));
    return ok != 0;
}

static u64 next_u64_locked(void) {
    u64 hw = 0;
    if (hw_rdrand64(&hw)) {
        state[0] ^= hw;
    }
    u64 s1 = state[0];
    const u64 s0 = state[1];
    state[0] = s0;
    s1 ^= s1 << 23;
    state[1] = s1 ^ s0 ^ (s1 >> 18) ^ (s0 >> 5);
    return state[1] + s0;
}

void random_stir(u64 entropy) {
    spin_lock(&rng_lock);
    state[0] ^= entropy + 0x9E3779B97F4A7C15ULL;
    state[1] ^= read_tsc() ^ pit_get_ticks();
    (void)next_u64_locked();
    spin_unlock(&rng_lock);
}

u64 random_u64(void) {
    spin_lock(&rng_lock);
    u64 v = next_u64_locked();
    spin_unlock(&rng_lock);
    return v;
}

usize random_bytes(void *buf, usize len) {
    if (!buf || len == 0) return 0;
    u8 *out = (u8 *)buf;
    spin_lock(&rng_lock);
    usize i = 0;
    while (i < len) {
        u64 r = next_u64_locked();
        for (int b = 0; b < 8 && i < len; b++) {
            out[i++] = (u8)(r & 0xFF);
            r >>= 8;
        }
    }
    spin_unlock(&rng_lock);
    return len;
}

void random_init(void) {
    spin_init(&rng_lock);
    has_rdrand = cpu_check_rdrand();
    random_stir(read_tsc() ^ (pit_get_ticks() << 16));
    log_printf("[OK] Entropy pool initialized (rdrand=%s)\n", has_rdrand ? "yes" : "no");
}
