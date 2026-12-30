//! Minimal Linux cgroup v2-style memory/CPU resource accounting.
pub const CGROUP_MAX: usize = 16;

#[derive(Copy, Clone)]
struct Cgroup {
    used: bool,
    mem_limit: u64,
    mem_usage: u64,
    cpu_quota_pct: u32,
}

const EMPTY_CG: Cgroup = Cgroup {
    used: false,
    mem_limit: u64::MAX,
    mem_usage: 0,
    cpu_quota_pct: 100,
};

static mut CGROUPS: [Cgroup; CGROUP_MAX] = [EMPTY_CG; CGROUP_MAX];

#[no_mangle]
pub unsafe extern "C" fn cgroup_create() -> i32 {
    let mut i = 0;
    while i < CGROUP_MAX {
        if !CGROUPS[i].used {
            CGROUPS[i] = Cgroup {
                used: true,
                mem_limit: u64::MAX,
                mem_usage: 0,
                cpu_quota_pct: 100,
            };
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn cgroup_set_mem_limit(id: i32, limit: u64) -> i32 {
    if id < 0 || id >= CGROUP_MAX as i32 || !CGROUPS[id as usize].used {
        return -1;
    }
    CGROUPS[id as usize].mem_limit = limit;
    0
}

#[no_mangle]
pub unsafe extern "C" fn cgroup_charge_mem(id: i32, bytes: u64) -> i32 {
    if id < 0 || id >= CGROUP_MAX as i32 || !CGROUPS[id as usize].used {
        return -1;
    }
    let cg = &mut CGROUPS[id as usize];
    let next = cg.mem_usage.saturating_add(bytes);
    if next > cg.mem_limit {
        return -12; /* ENOMEM */
    }
    cg.mem_usage = next;
    0
}

#[no_mangle]
pub unsafe extern "C" fn cgroup_uncharge_mem(id: i32, bytes: u64) {
    if id < 0 || id >= CGROUP_MAX as i32 || !CGROUPS[id as usize].used {
        return;
    }
    let cg = &mut CGROUPS[id as usize];
    cg.mem_usage = cg.mem_usage.saturating_sub(bytes);
}

#[no_mangle]
pub unsafe extern "C" fn cgroup_mem_usage(id: i32) -> u64 {
    if id < 0 || id >= CGROUP_MAX as i32 || !CGROUPS[id as usize].used {
        return 0;
    }
    CGROUPS[id as usize].mem_usage
}
