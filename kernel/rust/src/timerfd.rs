//! Linux-style timerfd periodic/one-shot timer descriptors.
pub const TIMERFD_MAX: usize = 32;

#[derive(Copy, Clone)]
struct TimerFd {
    used: bool,
    armed: bool,
    remaining: u64,
    interval: u64,
    expirations: u64,
}

const EMPTY_TFD: TimerFd = TimerFd {
    used: false,
    armed: false,
    remaining: 0,
    interval: 0,
    expirations: 0,
};

static mut TIMERFDS: [TimerFd; TIMERFD_MAX] = [EMPTY_TFD; TIMERFD_MAX];

#[no_mangle]
pub unsafe extern "C" fn timerfd_create() -> i32 {
    let mut i = 0;
    while i < TIMERFD_MAX {
        if !TIMERFDS[i].used {
            TIMERFDS[i] = EMPTY_TFD;
            TIMERFDS[i].used = true;
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn timerfd_settime(id: i32, initial_ticks: u64, interval_ticks: u64) -> i32 {
    if id < 0 || id >= TIMERFD_MAX as i32 || !TIMERFDS[id as usize].used {
        return -1;
    }
    let t = &mut TIMERFDS[id as usize];
    t.remaining = initial_ticks;
    t.interval = interval_ticks;
    t.armed = initial_ticks > 0;
    t.expirations = 0;
    0
}

#[no_mangle]
pub unsafe extern "C" fn timerfd_tick() {
    let mut i = 0;
    while i < TIMERFD_MAX {
        let t = &mut TIMERFDS[i];
        if t.used && t.armed {
            if t.remaining > 0 {
                t.remaining -= 1;
            }
            if t.remaining == 0 {
                t.expirations = t.expirations.saturating_add(1);
                if t.interval > 0 {
                    t.remaining = t.interval;
                } else {
                    t.armed = false;
                }
            }
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn timerfd_read(id: i32, out: *mut u64) -> i32 {
    if id < 0 || id >= TIMERFD_MAX as i32 || !TIMERFDS[id as usize].used || out.is_null() {
        return -1;
    }
    let t = &mut TIMERFDS[id as usize];
    if t.expirations == 0 {
        return -11; /* EAGAIN */
    }
    *out = t.expirations;
    t.expirations = 0;
    0
}

#[no_mangle]
pub unsafe extern "C" fn timerfd_close(id: i32) -> i32 {
    if id < 0 || id >= TIMERFD_MAX as i32 {
        return -1;
    }
    TIMERFDS[id as usize] = EMPTY_TFD;
    0
}
