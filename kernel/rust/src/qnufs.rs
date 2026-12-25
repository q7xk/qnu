// kernel/rust/src/qnufs.rs: QNUFS CoW extent/checksum/txg engine (qnufs_init, qnufs_super, qnufs_txg_begin).
//! QNUFS - clean-room CoW filesystem engine for QNU.
//!
//! Design inspirations (concept-level only, no source copied):
//! - Btrfs: copy-on-write extents, subvolume/snapshot trees, refcounted extents,
//!   generation counters.
//! - ZFS: checksummed blocks/extents verified on read, transaction-group (txg)
//!   style commit barrier, always-consistent-on-disk model.
//!
//! This module provides the extent/refcount/checksum/txg primitives used by the
//! VFS layer. It is intentionally small and freestanding (no_std, no alloc).

use core::ffi::c_void;

pub const QNUFS_BLOCK: u32 = 4096;
pub const QNUFS_MAGIC: u32 = 0x514E_5546; /* "QNUF" */
pub const QNUFS_FLAG_COW: u32 = 0x1;
pub const QNUFS_FLAG_SUBVOL: u32 = 0x2;
pub const QNUFS_FLAG_CHECKSUM: u32 = 0x4;

const MAX_EXTENTS: usize = 1024;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct QnufsExtentRec {
    pub data: *mut u8,
    pub cap: u32,
    pub refcount: u16,
    pub alive: u16,
    pub checksum: u32,
    pub generation: u32,
}

impl QnufsExtentRec {
    const fn empty() -> Self {
        Self { data: core::ptr::null_mut(), cap: 0, refcount: 0, alive: 0, checksum: 0, generation: 0 }
    }
}

#[repr(C)]
pub struct QnufsSuper {
    pub magic: u32,
    pub block_size: u32,
    pub txg: u64,
    pub synced_txg: u64,
    pub root_generation: u64,
    pub snapshots: u64,
}

static mut EXTENTS: [QnufsExtentRec; MAX_EXTENTS] = [QnufsExtentRec::empty(); MAX_EXTENTS];
static mut SUPER: QnufsSuper = QnufsSuper {
    magic: QNUFS_MAGIC,
    block_size: QNUFS_BLOCK,
    txg: 1,
    synced_txg: 1,
    root_generation: 1,
    snapshots: 0,
};

extern "C" {
    fn kmalloc(size: usize) -> *mut u8;
    fn kfree(p: *mut u8);
    fn rust_crc32(data: *const u8, len: u64) -> u32;
}

#[no_mangle]
pub unsafe extern "C" fn qnufs_init() {
    SUPER.magic = QNUFS_MAGIC;
    SUPER.block_size = QNUFS_BLOCK;
    SUPER.txg = 1;
    SUPER.synced_txg = 1;
    SUPER.root_generation = 1;
    SUPER.snapshots = 0;
    let mut i = 0usize;
    while i < MAX_EXTENTS { EXTENTS[i] = QnufsExtentRec::empty(); i += 1; }
}

#[no_mangle]
pub unsafe extern "C" fn qnufs_super() -> *const QnufsSuper { &SUPER as *const QnufsSuper }

#[no_mangle]
pub unsafe extern "C" fn qnufs_txg_begin() -> u64 {
    SUPER.txg = SUPER.txg.wrapping_add(1);
    SUPER.txg
}

#[no_mangle]
pub unsafe extern "C" fn qnufs_txg_commit() -> u64 {
    SUPER.synced_txg = SUPER.txg;
    SUPER.root_generation = SUPER.root_generation.wrapping_add(1);
    SUPER.synced_txg
}

#[no_mangle]
pub unsafe extern "C" fn qnufs_checksum(data: *const u8, len: u64) -> u32 {
    if data.is_null() || len == 0 { return 0; }
    rust_crc32(data, len)
}

unsafe fn find_extent(data: *mut u8) -> Option<usize> {
    if data.is_null() { return None; }
    let mut i = 0usize;
    while i < MAX_EXTENTS {
        let e = &EXTENTS[i];
        if e.alive != 0 && e.data == data { return Some(i); }
        i += 1;
    }
    None
}

unsafe fn alloc_slot() -> Option<usize> {
    let mut i = 0usize;
    while i < MAX_EXTENTS {
        if EXTENTS[i].alive == 0 { return Some(i); }
        i += 1;
    }
    None
}

/* Register an existing data buffer as a refcounted extent (refcount=1). */
#[no_mangle]
pub unsafe extern "C" fn qnufs_extent_adopt(data: *mut u8, cap: u32) -> i32 {
    if data.is_null() || cap == 0 { return -1; }
    if let Some(_) = find_extent(data) { return 0; }
    let Some(i) = alloc_slot() else { return -1; };
    EXTENTS[i] = QnufsExtentRec { data, cap, refcount: 1, alive: 1, checksum: 0, generation: SUPER.txg as u32 };
    0
}

/* Bump refcount for snapshot/clone sharing. */
#[no_mangle]
pub unsafe extern "C" fn qnufs_extent_hold(data: *mut u8) -> u16 {
    let Some(i) = find_extent(data) else { return 0; };
    EXTENTS[i].refcount = EXTENTS[i].refcount.saturating_add(1);
    EXTENTS[i].refcount
}

/* Release one reference; free when last reference drops. */
#[no_mangle]
pub unsafe extern "C" fn qnufs_extent_release(data: *mut u8) {
    let Some(i) = find_extent(data) else {
        if !data.is_null() { kfree(data); }
        return;
    };
    if EXTENTS[i].refcount > 0 { EXTENTS[i].refcount -= 1; }
    if EXTENTS[i].refcount == 0 {
        let p = EXTENTS[i].data;
        EXTENTS[i] = QnufsExtentRec::empty();
        if !p.is_null() { kfree(p); }
    }
}

/// CoW prepare: if extent is shared (refcount>1), clone it and return new buffer.
/// Returns (new_data, new_cap, did_cow). If not shared, returns original.
/// If the extent is not tracked yet (legacy/bootstrapped), it is adopted.
#[no_mangle]
pub unsafe extern "C" fn qnufs_cow_prepare(data: *mut u8, cap: u32, used: u32) -> QnufsCowResult {
    let mut res = QnufsCowResult { data, cap, copied: 0 };
    if data.is_null() { return res; }
    let idx = match find_extent(data) {
        Some(i) => i,
        None => {
            // adopt legacy extent so refcounting works going forward
            let _ = qnufs_extent_adopt(data, cap);
            match find_extent(data) { Some(i) => i, None => return res }
        }
    };
    if EXTENTS[idx].refcount <= 1 { return res; }
    // Btrfs-style COW: clone buffer, drop our ref on shared extent.
    let new_data = kmalloc(cap as usize);
    if new_data.is_null() { return res; }
    let copy_len = core::cmp::min(used as usize, cap as usize);
    if copy_len > 0 { core::ptr::copy_nonoverlapping(data, new_data, copy_len); }
    EXTENTS[idx].refcount -= 1;
    if EXTENTS[idx].refcount == 0 {
        // should not happen (we were shared) but be safe
        EXTENTS[idx] = QnufsExtentRec::empty();
    }
    // adopt new private extent
    if let Some(j) = alloc_slot() {
        EXTENTS[j] = QnufsExtentRec { data: new_data, cap, refcount: 1, alive: 1, checksum: 0, generation: SUPER.txg as u32 };
    }
    res.data = new_data;
    res.cap = cap;
    res.copied = 1;
    res
}

#[repr(C)]
pub struct QnufsCowResult {
    pub data: *mut u8,
    pub cap: u32,
    pub copied: u32,
}

/* Verify extent checksum. Returns 1 if ok/unchecked, 0 on mismatch. */
#[no_mangle]
pub unsafe extern "C" fn qnufs_verify(data: *const u8, len: u64, expected: u32) -> i32 {
    if data.is_null() || len == 0 || expected == 0 { return 1; }
    let got = rust_crc32(data, len);
    if got == expected { 1 } else { 0 }
}

/* Snapshot accounting (ZFS/Btrfs-like named snapshot counter). */
#[no_mangle]
pub unsafe extern "C" fn qnufs_snapshot_note() -> u64 {
    SUPER.snapshots = SUPER.snapshots.wrapping_add(1);
    qnufs_txg_commit();
    SUPER.snapshots
}


#[no_mangle]
pub unsafe extern "C" fn qnufs_stats(txg: *mut u64, synced: *mut u64, snaps: *mut u64) {
    if !txg.is_null() { *txg = SUPER.txg; }
    if !synced.is_null() { *synced = SUPER.synced_txg; }
    if !snaps.is_null() { *snaps = SUPER.snapshots; }
}
