//! Linux-style futex wait queue registry.
const FUTEX_MAX_WAITERS: usize = 64;

#[derive(Copy, Clone)]
struct Waiter {
    active: bool,
    addr: u64,
    pid: i32,
}

const EMPTY_WAITER: Waiter = Waiter {
    active: false,
    addr: 0,
    pid: -1,
};

static mut WAITERS: [Waiter; FUTEX_MAX_WAITERS] = [EMPTY_WAITER; FUTEX_MAX_WAITERS];

#[no_mangle]
pub unsafe extern "C" fn futex_enqueue(addr: u64, pid: i32) -> i32 {
    let mut i = 0;
    while i < FUTEX_MAX_WAITERS {
        if !WAITERS[i].active {
            WAITERS[i] = Waiter {
                active: true,
                addr,
                pid,
            };
            return 0;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn futex_wake_count(addr: u64, max_wake: i32) -> i32 {
    if max_wake <= 0 {
        return 0;
    }
    let mut woken: i32 = 0;
    let mut i = 0;
    while i < FUTEX_MAX_WAITERS && woken < max_wake {
        if WAITERS[i].active && WAITERS[i].addr == addr {
            WAITERS[i] = EMPTY_WAITER;
            woken += 1;
        }
        i += 1;
    }
    woken
}
