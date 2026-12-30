//! Minimal Linux namespace identifiers (PID, MNT, NET, UTS).
const MAX_PROCS: usize = 64;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct NsProxy {
    pub pid_ns: u32,
    pub mnt_ns: u32,
    pub net_ns: u32,
    pub uts_ns: u32,
}

const ROOT_NS: NsProxy = NsProxy {
    pid_ns: 0,
    mnt_ns: 0,
    net_ns: 0,
    uts_ns: 0,
};

static mut PROC_NS: [NsProxy; MAX_PROCS] = [ROOT_NS; MAX_PROCS];
static mut NEXT_NS_ID: u32 = 1;

#[no_mangle]
pub unsafe extern "C" fn ns_unshare_pid(pid: i32) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return -1;
    }
    PROC_NS[pid as usize].pid_ns = NEXT_NS_ID;
    NEXT_NS_ID = NEXT_NS_ID.wrapping_add(1);
    0
}

#[no_mangle]
pub unsafe extern "C" fn ns_unshare_net(pid: i32) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return -1;
    }
    PROC_NS[pid as usize].net_ns = NEXT_NS_ID;
    NEXT_NS_ID = NEXT_NS_ID.wrapping_add(1);
    0
}

#[no_mangle]
pub unsafe extern "C" fn ns_get_pid_ns(pid: i32) -> u32 {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return 0;
    }
    PROC_NS[pid as usize].pid_ns
}

#[no_mangle]
pub unsafe extern "C" fn ns_get_net_ns(pid: i32) -> u32 {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return 0;
    }
    PROC_NS[pid as usize].net_ns
}
