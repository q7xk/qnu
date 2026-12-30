//! Linux-style POSIX capability bitmask checks.
pub const CAP_CHOWN: u32 = 0;
pub const CAP_DAC_OVERRIDE: u32 = 1;
pub const CAP_KILL: u32 = 5;
pub const CAP_SETGID: u32 = 6;
pub const CAP_SETUID: u32 = 7;
pub const CAP_NET_BIND_SERVICE: u32 = 10;
pub const CAP_NET_ADMIN: u32 = 12;
pub const CAP_NET_RAW: u32 = 13;
pub const CAP_SYS_MODULE: u32 = 16;
pub const CAP_SYS_RAWIO: u32 = 17;
pub const CAP_SYS_ADMIN: u32 = 21;
pub const CAP_SYS_BOOT: u32 = 22;
pub const CAP_SYS_TIME: u32 = 25;

const MAX_PROCS: usize = 64;
static mut CAPS: [u64; MAX_PROCS] = [u64::MAX; MAX_PROCS];

#[no_mangle]
pub unsafe extern "C" fn cap_has(pid: i32, cap: u32) -> bool {
    if pid < 0 || pid >= MAX_PROCS as i32 || cap >= 64 {
        return false;
    }
    (CAPS[pid as usize] & (1u64 << cap)) != 0
}

#[no_mangle]
pub unsafe extern "C" fn cap_grant(pid: i32, cap: u32) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 || cap >= 64 {
        return -1;
    }
    CAPS[pid as usize] |= 1u64 << cap;
    0
}

#[no_mangle]
pub unsafe extern "C" fn cap_revoke(pid: i32, cap: u32) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 || cap >= 64 {
        return -1;
    }
    CAPS[pid as usize] &= !(1u64 << cap);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cap_set(pid: i32, mask: u64) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return -1;
    }
    CAPS[pid as usize] = mask;
    0
}
