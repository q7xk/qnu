//! Linux/SysV-style shared memory segment registry.
pub const SHM_MAX_SEGS: usize = 16;

#[derive(Copy, Clone)]
struct ShmSeg {
    used: bool,
    key: u32,
    size: usize,
    phys: u64,
    refs: u32,
}

const EMPTY_SEG: ShmSeg = ShmSeg {
    used: false,
    key: 0,
    size: 0,
    phys: 0,
    refs: 0,
};

static mut SHM_SEGS: [ShmSeg; SHM_MAX_SEGS] = [EMPTY_SEG; SHM_MAX_SEGS];

#[no_mangle]
pub unsafe extern "C" fn shm_create(key: u32, size: usize, phys: u64) -> i32 {
    let mut i = 0;
    while i < SHM_MAX_SEGS {
        if SHM_SEGS[i].used && SHM_SEGS[i].key == key {
            return i as i32;
        }
        i += 1;
    }
    i = 0;
    while i < SHM_MAX_SEGS {
        if !SHM_SEGS[i].used {
            SHM_SEGS[i] = ShmSeg {
                used: true,
                key,
                size,
                phys,
                refs: 0,
            };
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn shm_attach(id: i32) -> u64 {
    if id < 0 || id >= SHM_MAX_SEGS as i32 || !SHM_SEGS[id as usize].used {
        return 0;
    }
    SHM_SEGS[id as usize].refs = SHM_SEGS[id as usize].refs.saturating_add(1);
    SHM_SEGS[id as usize].phys
}

#[no_mangle]
pub unsafe extern "C" fn shm_detach(id: i32) -> i32 {
    if id < 0 || id >= SHM_MAX_SEGS as i32 || !SHM_SEGS[id as usize].used {
        return -1;
    }
    if SHM_SEGS[id as usize].refs > 0 {
        SHM_SEGS[id as usize].refs -= 1;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn shm_destroy(id: i32) -> i32 {
    if id < 0 || id >= SHM_MAX_SEGS as i32 || !SHM_SEGS[id as usize].used {
        return -1;
    }
    if SHM_SEGS[id as usize].refs != 0 {
        return -1;
    }
    SHM_SEGS[id as usize] = EMPTY_SEG;
    0
}
