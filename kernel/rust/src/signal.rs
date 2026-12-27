// kernel/rust/src/signal.rs: global signal mask and delivery helpers (signal_send, signal_kill_pgid, signal_procmask).
const POSIX_SIGKILL: i32 = 9;
const POSIX_SIGSTOP: i32 = 19;
const POSIX_NSIG: i32 = 32;

const SIG_BLOCK: i32 = 0;
const SIG_UNBLOCK: i32 = 1;
const SIG_SETMASK: i32 = 2;

static mut GLOBAL_MASK: u32 = 0;
static mut GLOBAL_PENDING: u32 = 0;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
}

#[no_mangle]
pub unsafe extern "C" fn signal_send(pid: i32, sig: i32) -> i32 {
    if sig <= 0 || sig >= POSIX_NSIG {
        return -1;
    }
    if pid <= 0 {
        return -1;
    }
    let bit = 1u32 << (sig as u32);
    if sig != POSIX_SIGKILL && sig != POSIX_SIGSTOP && (GLOBAL_MASK & bit) != 0 {
        GLOBAL_PENDING |= bit;
        return 0;
    }
    log_printf(
        b"[SIGNAL] delivered sig=%d to pid=%d\n\0".as_ptr(),
        sig,
        pid,
    );
    0
}

#[no_mangle]
pub unsafe extern "C" fn signal_kill_pgid(pgid: i32, sig: i32) -> i32 {
    if pgid <= 0 || sig <= 0 || sig >= POSIX_NSIG {
        return -1;
    }
    log_printf(
        b"[SIGNAL] delivered sig=%d to pgid=%d\n\0".as_ptr(),
        sig,
        pgid,
    );
    0
}

#[no_mangle]
pub unsafe extern "C" fn signal_procmask(
    how: i32,
    set: *const u32,
    oldset: *mut u32,
) -> i32 {
    if !oldset.is_null() {
        *oldset = GLOBAL_MASK;
    }
    if set.is_null() {
        return 0;
    }
    let s = *set & !((1u32 << POSIX_SIGKILL) | (1u32 << POSIX_SIGSTOP));
    if how == SIG_BLOCK {
        GLOBAL_MASK |= s;
    } else if how == SIG_UNBLOCK {
        GLOBAL_MASK &= !s;
    } else if how == SIG_SETMASK {
        GLOBAL_MASK = s;
    } else {
        return -1;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn signal_pending() -> u32 {
    GLOBAL_PENDING
}
