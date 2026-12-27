// kernel/rust/src/timer.rs: PIT-driven kernel timer wheel, monotonic uptime and heartbeat.
use crate::abi::{BootInfo, Sysinfo};
use core::ffi::c_void;
use core::sync::atomic::{AtomicU32, AtomicU64, Ordering};

pub const TIMER_TICK_MS: u64 = 10; /* PIT is programmed for 100 Hz */
const MAX_TIMERS: usize = 32;

pub type TimerFn = unsafe extern "C" fn(*mut c_void);

#[repr(C)]
#[derive(Copy, Clone)]
struct Timer {
    active: bool,
    remaining: u64,
    period: u64,
    cb: Option<TimerFn>,
    arg: *mut c_void,
    fires: u64,
}

static mut TIMERS: [Timer; MAX_TIMERS] = [Timer {
    active: false,
    remaining: 0,
    period: 0,
    cb: None,
    arg: core::ptr::null_mut(),
    fires: 0,
}; MAX_TIMERS];
static TICKS: AtomicU64 = AtomicU64::new(0);
static LOCK: AtomicU32 = AtomicU32::new(0);
static HEARTBEAT: AtomicU64 = AtomicU64::new(0);
static INITIALIZED: AtomicU32 = AtomicU32::new(0);

extern "C" {
    fn log_ok(msg: *const u8);
    fn boot_info_get() -> *const BootInfo;
    fn pmm_free_pages() -> u64;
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

unsafe extern "C" fn heartbeat_cb(_arg: *mut c_void) {
    HEARTBEAT.fetch_add(1, Ordering::Relaxed);
}

#[no_mangle]
pub unsafe extern "C" fn timer_init() {
    if INITIALIZED.swap(1, Ordering::SeqCst) != 0 {
        return;
    }
    lock();
    let mut i = 0;
    while i < MAX_TIMERS {
        TIMERS[i].active = false;
        TIMERS[i].fires = 0;
        i += 1;
    }
    unlock();
    /* One-second periodic heartbeat proving periodic timer support. */
    timer_after_ms(1000, 1000, Some(heartbeat_cb), core::ptr::null_mut());
    log_ok(b"Kernel timer subsystem initialized\0".as_ptr());
}

/// Schedule a callback after `delay_ms`; `period_ms == 0` means one-shot.
/// Returns a non-negative timer id, or -1 when the timer table is full.
#[no_mangle]
pub unsafe extern "C" fn timer_after_ms(
    delay_ms: u64,
    period_ms: u64,
    cb: Option<TimerFn>,
    arg: *mut c_void,
) -> i32 {
    if cb.is_none() {
        return -1;
    }
    let delay_ticks = (delay_ms + TIMER_TICK_MS - 1) / TIMER_TICK_MS;
    let period_ticks = if period_ms == 0 {
        0
    } else {
        (period_ms + TIMER_TICK_MS - 1) / TIMER_TICK_MS
    };
    lock();
    let mut i = 0;
    while i < MAX_TIMERS {
        if !TIMERS[i].active {
            TIMERS[i].active = true;
            TIMERS[i].remaining = if delay_ticks == 0 { 1 } else { delay_ticks };
            TIMERS[i].period = period_ticks;
            TIMERS[i].cb = cb;
            TIMERS[i].arg = arg;
            TIMERS[i].fires = 0;
            unlock();
            return i as i32;
        }
        i += 1;
    }
    unlock();
    -1
}

#[no_mangle]
pub unsafe extern "C" fn timer_cancel(id: i32) -> i32 {
    if id < 0 || id >= MAX_TIMERS as i32 {
        return -1;
    }
    lock();
    if !TIMERS[id as usize].active {
        unlock();
        return -1;
    }
    TIMERS[id as usize].active = false;
    TIMERS[id as usize].cb = None;
    unlock();
    0
}

/// Called once per PIT tick (10 ms); invokes due callbacks outside the spinlock.
#[no_mangle]
pub unsafe extern "C" fn timer_tick() {
    let mut due: [(Option<TimerFn>, *mut c_void); 8] = [(None, core::ptr::null_mut()); 8];
    let mut n_due = 0usize;

    TICKS.fetch_add(1, Ordering::Relaxed);
    lock();
    let mut i = 0;
    while i < MAX_TIMERS {
        let t = &mut TIMERS[i];
        if t.active && t.remaining > 0 {
            t.remaining -= 1;
            if t.remaining == 0 {
                if let Some(cb) = t.cb {
                    if n_due < due.len() {
                        due[n_due] = (Some(cb), t.arg);
                        n_due += 1;
                    }
                    t.fires += 1;
                }
                if t.period > 0 {
                    t.remaining = t.period;
                } else {
                    t.active = false;
                    t.cb = None;
                }
            }
        }
        i += 1;
    }
    unlock();

    let mut k = 0;
    while k < n_due {
        if let Some(cb) = due[k].0 {
            cb(due[k].1);
        }
        k += 1;
    }
}

#[no_mangle]
pub extern "C" fn timer_ticks() -> u64 {
    TICKS.load(Ordering::Relaxed)
}

#[no_mangle]
pub extern "C" fn timer_uptime_ms() -> u64 {
    TICKS.load(Ordering::Relaxed) * TIMER_TICK_MS
}

#[no_mangle]
pub extern "C" fn timer_uptime_sec() -> u64 {
    timer_uptime_ms() / 1000
}

#[no_mangle]
pub extern "C" fn timer_heartbeats() -> u64 {
    HEARTBEAT.load(Ordering::Relaxed)
}

#[no_mangle]
pub unsafe extern "C" fn timer_active_count() -> u32 {
    lock();
    let mut n = 0u32;
    let mut i = 0;
    while i < MAX_TIMERS {
        if TIMERS[i].active {
            n += 1;
        }
        i += 1;
    }
    unlock();
    n
}

#[no_mangle]
pub unsafe extern "C" fn timer_fires(id: i32) -> u64 {
    if id < 0 || id >= MAX_TIMERS as i32 {
        return 0;
    }
    lock();
    let fires = TIMERS[id as usize].fires;
    unlock();
    fires
}

/// Fills the Linux-compatible `struct sysinfo` invoked by syscall 99.
#[no_mangle]
pub unsafe extern "C" fn qnu_sysinfo(out: *mut Sysinfo) -> i32 {
    if out.is_null() {
        return -14; /* EFAULT */
    }
    let bi = boot_info_get();
    let total = if bi.is_null() { 0 } else { (*bi).total_memory };
    let free = pmm_free_pages() * 4096;
    core::ptr::write_bytes(out, 0, 1);
    (*out).uptime = timer_uptime_sec() as i64;
    (*out).loads = [0, 0, 0]; /* run-queue load sampling not implemented yet */
    (*out).totalram = total;
    (*out).freeram = if free <= total { free } else { total };
    (*out).procs = 1;
    (*out).mem_unit = 1;
    0
}
