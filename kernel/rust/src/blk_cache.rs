// kernel/rust/src/blk_cache.rs: block device cache layer (blk_cache_read, blk_cache_flush).
use core::ffi::c_void;

const CACHE_N: usize = 32;

#[derive(Copy, Clone)]
struct CacheEnt {
    name: [u8; 16],
    lba: u64,
    data: [u8; 512],
    valid: bool,
    age: u64,
}

impl CacheEnt {
    const fn empty() -> Self {
        Self {
            name: [0; 16],
            lba: 0,
            data: [0; 512],
            valid: false,
            age: 0,
        }
    }
}

static mut CACHE: [CacheEnt; CACHE_N] = [CacheEnt::empty(); CACHE_N];
static mut TICK: u64 = 0;

extern "C" {
    fn blk_read(name: *const u8, lba: u64, count: u32, buf: *mut c_void) -> i32;
}

unsafe fn name_eq(a: &[u8; 16], b: *const u8) -> bool {
    let mut i = 0usize;
    while i < 16 {
        let cb = *b.add(i);
        if a[i] != cb {
            return false;
        }
        if a[i] == 0 {
            return true;
        }
        i += 1;
    }
    *b.add(16) == 0
}

#[no_mangle]
pub unsafe extern "C" fn blk_cache_read(
    name: *const u8,
    lba: u64,
    count: u32,
    buf: *mut c_void,
) -> i32 {
    if name.is_null() || buf.is_null() {
        return -1;
    }
    let out = buf as *mut u8;
    for i in 0..count {
        let dst = out.add((i as usize) * 512);
        let cur_lba = lba + i as u64;
        let mut hit = false;
        for c in 0..CACHE_N {
            if CACHE[c].valid && CACHE[c].lba == cur_lba && name_eq(&CACHE[c].name, name) {
                core::ptr::copy_nonoverlapping(CACHE[c].data.as_ptr(), dst, 512);
                TICK += 1;
                CACHE[c].age = TICK;
                hit = true;
                break;
            }
        }
        if hit {
            continue;
        }
        if blk_read(name, cur_lba, 1, dst as *mut c_void) < 0 {
            return -1;
        }
        let mut slot = 0usize;
        let mut min_age = u64::MAX;
        for c in 0..CACHE_N {
            if !CACHE[c].valid {
                slot = c;
                break;
            }
            if CACHE[c].age < min_age {
                min_age = CACHE[c].age;
                slot = c;
            }
        }
        CACHE[slot].valid = true;
        CACHE[slot].lba = cur_lba;
        TICK += 1;
        CACHE[slot].age = TICK;
        let mut k = 0usize;
        while k < 15 && *name.add(k) != 0 {
            CACHE[slot].name[k] = *name.add(k);
            k += 1;
        }
        CACHE[slot].name[k] = 0;
        core::ptr::copy_nonoverlapping(dst, CACHE[slot].data.as_mut_ptr(), 512);
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn blk_cache_flush() {
    for i in 0..CACHE_N {
        CACHE[i].valid = false;
    }
}
