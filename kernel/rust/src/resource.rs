//! Linux 1.0 kernel/resource.c equivalent: per-process rlimit table.
pub const RLIMIT_NOFILE: usize = 7;
pub const RLIMIT_AS: usize = 9;
pub const RLIMIT_NPROC: usize = 6;
pub const RLIM_NLIMITS: usize = 16;
const MAX_PROCS: usize = 64;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct Rlimit {
    pub cur: u64,
    pub max: u64,
}

const DEFAULT_LIM: Rlimit = Rlimit {
    cur: u64::MAX,
    max: u64::MAX,
};

static mut LIMITS: [[Rlimit; RLIM_NLIMITS]; MAX_PROCS] = [[DEFAULT_LIM; RLIM_NLIMITS]; MAX_PROCS];

#[no_mangle]
pub unsafe extern "C" fn rlimit_set(pid: i32, res: usize, cur: u64, max: u64) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 || res >= RLIM_NLIMITS || cur > max {
        return -22; /* EINVAL */
    }
    LIMITS[pid as usize][res] = Rlimit { cur, max };
    0
}

#[no_mangle]
pub unsafe extern "C" fn rlimit_get(pid: i32, res: usize, out: *mut Rlimit) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 || res >= RLIM_NLIMITS || out.is_null() {
        return -22;
    }
    *out = LIMITS[pid as usize][res];
    0
}
