//! Linux-style seccomp syscall filter (strict & allow-list modes).
pub const SECCOMP_MODE_DISABLED: u32 = 0;
pub const SECCOMP_MODE_STRICT: u32 = 1;
pub const SECCOMP_MODE_FILTER: u32 = 2;

const MAX_PROCS: usize = 64;
const MAX_SYSCALL_NR: usize = 512;

#[derive(Copy, Clone)]
struct SeccompState {
    mode: u32,
    allow_bits: [u64; MAX_SYSCALL_NR / 64],
}

const EMPTY_STATE: SeccompState = SeccompState {
    mode: SECCOMP_MODE_DISABLED,
    allow_bits: [0u64; MAX_SYSCALL_NR / 64],
};

static mut STATES: [SeccompState; MAX_PROCS] = [EMPTY_STATE; MAX_PROCS];

#[no_mangle]
pub unsafe extern "C" fn seccomp_set_mode(pid: i32, mode: u32) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 || mode > SECCOMP_MODE_FILTER {
        return -1;
    }
    STATES[pid as usize].mode = mode;
    0
}

#[no_mangle]
pub unsafe extern "C" fn seccomp_allow_syscall(pid: i32, nr: u64) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 || nr as usize >= MAX_SYSCALL_NR {
        return -1;
    }
    let idx = (nr / 64) as usize;
    let bit = 1u64 << (nr % 64);
    STATES[pid as usize].allow_bits[idx] |= bit;
    0
}

#[no_mangle]
pub unsafe extern "C" fn seccomp_check(pid: i32, nr: u64) -> bool {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return true;
    }
    let st = &STATES[pid as usize];
    match st.mode {
        SECCOMP_MODE_DISABLED => true,
        /* Strict mode: only read(0), write(1), exit(60), rt_sigreturn(15), exit_group(231) */
        SECCOMP_MODE_STRICT => matches!(nr, 0 | 1 | 15 | 60 | 231),
        SECCOMP_MODE_FILTER => {
            if nr as usize >= MAX_SYSCALL_NR {
                return false;
            }
            let idx = (nr / 64) as usize;
            let bit = 1u64 << (nr % 64);
            (st.allow_bits[idx] & bit) != 0
        }
        _ => false,
    }
}
