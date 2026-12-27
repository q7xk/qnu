// kernel/rust/src/dmesg.rs: kernel ring buffer for log messages (dmesg_init, dmesg_putc, dmesg_write).
use core::sync::atomic::{AtomicU32, Ordering};

const DMESG_BUF_SIZE: usize = 16384;

static mut RING: [u8; DMESG_BUF_SIZE] = [0; DMESG_BUF_SIZE];
static mut WRITE_POS: usize = 0;
static mut USED_LEN: usize = 0;
static LOCK: AtomicU32 = AtomicU32::new(0);

extern "C" {
    fn log_ok(msg: *const u8);
}

unsafe fn lock() {
    while LOCK
        .compare_exchange(0, 1, Ordering::Acquire, Ordering::Relaxed)
        .is_err()
    {
        while LOCK.load(Ordering::Relaxed) != 0 {
            #[cfg(target_arch = "x86_64")]
            core::arch::asm!("pause", options(nomem, nostack, preserves_flags));
        }
    }
}

unsafe fn unlock() {
    LOCK.store(0, Ordering::Release);
}

unsafe fn push_byte(c: u8) {
    RING[WRITE_POS] = c;
    WRITE_POS = (WRITE_POS + 1) % DMESG_BUF_SIZE;
    if USED_LEN < DMESG_BUF_SIZE {
        USED_LEN += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn dmesg_init() {
    LOCK.store(0, Ordering::Release);
    WRITE_POS = 0;
    USED_LEN = 0;
    log_ok(b"dmesg ring buffer initialized\0".as_ptr());
}

#[no_mangle]
pub unsafe extern "C" fn dmesg_putc(c: u8) {
    lock();
    push_byte(c);
    unlock();
}

#[no_mangle]
pub unsafe extern "C" fn dmesg_write(s: *const u8, len: usize) {
    if s.is_null() || len == 0 {
        return;
    }
    lock();
    let mut i: usize = 0;
    while i < len {
        push_byte(*s.add(i));
        i += 1;
    }
    unlock();
}

#[no_mangle]
pub unsafe extern "C" fn dmesg_read(out: *mut u8, max_len: usize) -> usize {
    if out.is_null() || max_len == 0 {
        return 0;
    }
    lock();
    let n = if USED_LEN < max_len { USED_LEN } else { max_len };
    let start = (WRITE_POS + DMESG_BUF_SIZE - USED_LEN) % DMESG_BUF_SIZE;
    let mut i: usize = 0;
    while i < n {
        *out.add(i) = RING[(start + i) % DMESG_BUF_SIZE];
        i += 1;
    }
    unlock();
    n
}

#[no_mangle]
pub unsafe extern "C" fn dmesg_len() -> usize {
    lock();
    let n = USED_LEN;
    unlock();
    n
}
