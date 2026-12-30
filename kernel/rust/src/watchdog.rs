//! Kernel soft-watchdog timer to detect hung tasks or deadlocks.
use core::sync::atomic::{AtomicBool, AtomicU64, Ordering};

static WATCHDOG_ENABLED: AtomicBool = AtomicBool::new(false);
static WATCHDOG_TIMEOUT_TICKS: AtomicU64 = AtomicU64::new(1000);
static WATCHDOG_ELAPSED: AtomicU64 = AtomicU64::new(0);
static WATCHDOG_EXPIRED: AtomicBool = AtomicBool::new(false);

#[no_mangle]
pub extern "C" fn watchdog_init(timeout_ticks: u64) {
    WATCHDOG_TIMEOUT_TICKS.store(if timeout_ticks == 0 { 1000 } else { timeout_ticks }, Ordering::SeqCst);
    WATCHDOG_ELAPSED.store(0, Ordering::SeqCst);
    WATCHDOG_EXPIRED.store(false, Ordering::SeqCst);
    WATCHDOG_ENABLED.store(true, Ordering::SeqCst);
}

#[no_mangle]
pub extern "C" fn watchdog_pet() {
    WATCHDOG_ELAPSED.store(0, Ordering::Release);
    WATCHDOG_EXPIRED.store(false, Ordering::Release);
}

#[no_mangle]
pub extern "C" fn watchdog_tick() -> bool {
    if !WATCHDOG_ENABLED.load(Ordering::Relaxed) {
        return false;
    }
    let elapsed = WATCHDOG_ELAPSED.fetch_add(1, Ordering::Relaxed) + 1;
    if elapsed >= WATCHDOG_TIMEOUT_TICKS.load(Ordering::Relaxed) {
        WATCHDOG_EXPIRED.store(true, Ordering::Release);
        return true;
    }
    false
}

#[no_mangle]
pub extern "C" fn watchdog_is_expired() -> bool {
    WATCHDOG_EXPIRED.load(Ordering::Acquire)
}
