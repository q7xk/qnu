//! Linux 1.0 ipc/sem.c equivalent: SysV semaphore set registry.
pub const SEM_MAX_SETS: usize = 16;

#[derive(Copy, Clone)]
struct SemSet {
    used: bool,
    key: u32,
    val: i32,
}

static mut SEM_SETS: [SemSet; SEM_MAX_SETS] = [SemSet {
    used: false,
    key: 0,
    val: 0,
}; SEM_MAX_SETS];

#[no_mangle]
pub unsafe extern "C" fn semget(key: u32, initial: i32) -> i32 {
    let mut i = 0;
    while i < SEM_MAX_SETS {
        if SEM_SETS[i].used && SEM_SETS[i].key == key {
            return i as i32;
        }
        i += 1;
    }
    i = 0;
    while i < SEM_MAX_SETS {
        if !SEM_SETS[i].used {
            SEM_SETS[i] = SemSet {
                used: true,
                key,
                val: initial,
            };
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn semop(id: i32, delta: i32) -> i32 {
    if id < 0 || id >= SEM_MAX_SETS as i32 || !SEM_SETS[id as usize].used {
        return -22;
    }
    let next = SEM_SETS[id as usize].val + delta;
    if next < 0 {
        return -11; /* EAGAIN */
    }
    SEM_SETS[id as usize].val = next;
    0
}

#[no_mangle]
pub unsafe extern "C" fn semctl_getval(id: i32) -> i32 {
    if id < 0 || id >= SEM_MAX_SETS as i32 || !SEM_SETS[id as usize].used {
        return -22;
    }
    SEM_SETS[id as usize].val
}
