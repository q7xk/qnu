// kernel/rust/src/random.rs: defines random_stir, random_u64, random_bytes.
use core::sync::atomic::{AtomicU32, Ordering};

extern "C" {
    fn pit_get_ticks() -> u64;
    fn log_printf(fmt: *const u8, ...);
}

static mut STATE: [u64; 2] = [0x9E3779B97F4A7C15u64, 0xBF58476D1CE4E5B9u64];
static LOCK: AtomicU32 = AtomicU32::new(0);

#[inline(always)]
fn lock() {
    while LOCK.compare_exchange(0, 1, Ordering::Acquire, Ordering::Relaxed).is_err() {
        while LOCK.load(Ordering::Relaxed) != 0 {
            #[cfg(target_arch = "x86_64")]
            unsafe { core::arch::asm!("pause", options(nomem, nostack, preserves_flags)); }
        }
    }
}

#[inline(always)]
fn unlock() {
    LOCK.store(0, Ordering::Release);
}

#[inline(always)]
unsafe fn read_tsc() -> u64 {
    #[cfg(target_arch = "x86_64")]
    {
        let lo: u32;
        let hi: u32;
        core::arch::asm!("rdtsc", out("eax") lo, out("edx") hi, options(nomem, nostack, preserves_flags));
        ((hi as u64) << 32) | (lo as u64)
    }
    #[cfg(not(target_arch = "x86_64"))]
    {
        pit_get_ticks()
    }
}

unsafe fn next_u64_locked() -> u64 {
    let mut s1 = core::ptr::read_volatile(&STATE[0]);
    let s0 = core::ptr::read_volatile(&STATE[1]);
    core::ptr::write_volatile(&mut STATE[0], s0);
    s1 ^= s1 << 23;
    let s1n = s1 ^ s0 ^ (s1 >> 18) ^ (s0 >> 5);
    core::ptr::write_volatile(&mut STATE[1], s1n);
    s1n.wrapping_add(s0)
}

#[no_mangle]
pub unsafe extern "C" fn random_stir(entropy: u64) {
    lock();
    let s0 = core::ptr::read_volatile(&STATE[0]) ^ entropy.wrapping_add(0x9E3779B97F4A7C15u64);
    let s1 = core::ptr::read_volatile(&STATE[1]) ^ read_tsc() ^ (pit_get_ticks() << 16);
    core::ptr::write_volatile(&mut STATE[0], s0);
    core::ptr::write_volatile(&mut STATE[1], s1);
    let _ = next_u64_locked();
    unlock();
}

#[no_mangle]
pub unsafe extern "C" fn random_u64() -> u64 {
    lock();
    let v = next_u64_locked();
    unlock();
    v
}

#[no_mangle]
pub unsafe extern "C" fn random_bytes(buf: *mut u8, len: usize) -> usize {
    if buf.is_null() || len == 0 {
        return 0;
    }
    lock();
    let mut i: usize = 0;
    while i < len {
        let mut r = next_u64_locked();
        let mut b = 0;
        while b < 8 && i < len {
            *buf.add(i) = (r & 0xFF) as u8;
            r >>= 8;
            i += 1;
            b += 1;
        }
    }
    unlock();
    len
}

#[no_mangle]
pub unsafe extern "C" fn random_init() {
    // Seed from TSC/PIT (clean-room xorshift64*). RDRAND can be layered later.
    random_stir(read_tsc() ^ (pit_get_ticks() << 16));
    let msg = b"[OK] Entropy pool initialized (xorshift64*)\n\0".as_ptr();
    log_printf(msg);
}
