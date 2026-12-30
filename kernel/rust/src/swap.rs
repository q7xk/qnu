//! Linux 1.0 mm/swap.c equivalent: swap slot bitmap tracker.
const SWAP_SLOTS: usize = 1024;
static mut SWAP_BITMAP: [u64; SWAP_SLOTS / 64] = [0u64; SWAP_SLOTS / 64];
static mut SWAP_USED: usize = 0;

#[no_mangle]
pub unsafe extern "C" fn swap_alloc_slot() -> i32 {
    let mut i = 0;
    while i < SWAP_SLOTS {
        let word = i / 64;
        let bit = 1u64 << (i % 64);
        if (SWAP_BITMAP[word] & bit) == 0 {
            SWAP_BITMAP[word] |= bit;
            SWAP_USED += 1;
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn swap_free_slot(slot: i32) -> i32 {
    if slot < 0 || slot as usize >= SWAP_SLOTS {
        return -22;
    }
    let s = slot as usize;
    let word = s / 64;
    let bit = 1u64 << (s % 64);
    if (SWAP_BITMAP[word] & bit) != 0 {
        SWAP_BITMAP[word] &= !bit;
        if SWAP_USED > 0 {
            SWAP_USED -= 1;
        }
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn swap_used_slots() -> usize {
    SWAP_USED
}

#[no_mangle]
pub unsafe extern "C" fn swap_total_slots() -> usize {
    SWAP_SLOTS
}
