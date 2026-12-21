//! Capability/handle table for QNU kernel objects.
//!
//! Clean-room design inspired by the *concepts* of Zircon handles and
//! seL4 capabilities (unforgeable references carrying a rights set),
//! written from scratch for QNU. No code is copied from Fuchsia, seL4,
//! Linux, or any BSD kernel; see docs/MODULES_RUST.md for the policy.
//!
//! Model (v1):
//! - The kernel owns a small number of handle *tables*. A handle is a
//!   32-bit token encoding (table, generation, slot index). The
//!   generation makes stale handles detectable after close/reuse (ABA).
//! - Each occupied slot names an (obj_type, object_id) pair plus a
//!   rights bitmask. `object_id` is subsystem-defined (e.g. an IPC
//!   channel index); this module never dereferences it.
//! - `duplicate` mints a new handle in the same table with a *subset*
//!   of the source rights and requires the DUPLICATE right.
//! - `transfer` moves a handle to another table (source invalidated)
//!   and requires the TRANSFER right.
//! - `revoke`/`close` invalidate a handle immediately.
//!
//! Known v1 limitations (documented, not hidden): tables live in the
//! kernel global space rather than per-process address spaces, and
//! there is no locking (single scheduled CPU today, like the rest of
//! the Rust storage stack). Per-process tables keyed by `proc_t` and
//! IRQ-safe locking are the next step before any syscall exposes this.

pub const MAX_TABLES: usize = 4;
pub const SLOTS_PER_TABLE: usize = 64;

pub const RIGHT_READ: u32 = 1 << 0;
pub const RIGHT_WRITE: u32 = 1 << 1;
pub const RIGHT_EXECUTE: u32 = 1 << 2;
pub const RIGHT_DUPLICATE: u32 = 1 << 3;
pub const RIGHT_TRANSFER: u32 = 1 << 4;
pub const RIGHTS_ALL: u32 = RIGHT_READ
    | RIGHT_WRITE
    | RIGHT_EXECUTE
    | RIGHT_DUPLICATE
    | RIGHT_TRANSFER;

// Object types are subsystem-owned numbers; these are the base set.
pub const OBJ_NONE: u32 = 0;
pub const OBJ_CHANNEL: u32 = 1;
pub const OBJ_PORT: u32 = 2;
pub const OBJ_MEMORY: u32 = 3;
pub const OBJ_PROCESS: u32 = 4;
pub const OBJ_VM_OBJECT: u32 = 5;
pub const OBJ_FILE: u32 = 6;

const GENERATION_MASK: u32 = (1 << 20) - 1;

#[derive(Copy, Clone)]
struct Slot {
    occupied: bool,
    generation: u32,
    obj_type: u32,
    object_id: u64,
    rights: u32,
}

impl Slot {
    const EMPTY: Slot = Slot {
        occupied: false,
        generation: 0,
        obj_type: OBJ_NONE,
        object_id: 0,
        rights: 0,
    };
}

static mut TABLES: [[Slot; SLOTS_PER_TABLE]; MAX_TABLES] =
    [[Slot::EMPTY; SLOTS_PER_TABLE]; MAX_TABLES];

/// Single unsafe access point for the table storage. The kernel runs
/// one scheduled CPU and all callers are kernel-internal (documented
/// v1 limitation in the module docs), so no locking is taken here.
fn tables() -> &'static mut [[Slot; SLOTS_PER_TABLE]; MAX_TABLES] {
    unsafe { &mut *core::ptr::addr_of_mut!(TABLES) }
}

fn tables_ref() -> &'static [[Slot; SLOTS_PER_TABLE]; MAX_TABLES] {
    unsafe { &*core::ptr::addr_of!(TABLES) }
}

fn make_handle(table: usize, generation: u32, index: usize) -> u32 {
    ((table as u32) << 28) | ((generation & GENERATION_MASK) << 8) | (index as u32)
}

fn split_handle(handle: u32) -> (usize, usize, u32) {
    let table = (handle >> 28) as usize;
    let generation = (handle >> 8) & GENERATION_MASK;
    let index = (handle & 0xFF) as usize;
    (table, index, generation)
}

pub fn init() {
    for t in tables().iter_mut() {
        for s in t.iter_mut() {
            *s = Slot::EMPTY;
        }
    }
}

/// Allocate a slot in `table`. Returns the handle, or None if the table
/// id is invalid or full. Handle 0 is never returned (invalid handle).
pub fn create(table: u32, obj_type: u32, object_id: u64, rights: u32) -> Option<u32> {
    let table = table as usize;
    if table >= MAX_TABLES || obj_type == OBJ_NONE {
        return None;
    }
    for (i, s) in tables()[table].iter_mut().enumerate() {
        if !s.occupied {
            s.occupied = true;
            s.generation = (s.generation + 1) & GENERATION_MASK;
            if s.generation == 0 {
                s.generation = 1;
            }
            s.obj_type = obj_type;
            s.object_id = object_id;
            s.rights = rights & RIGHTS_ALL;
            return Some(make_handle(table, s.generation, i));
        }
    }
    None
}

/// Validate `handle` (table bounds, occupied, generation) and that the
/// slot carries every right in `required`.
pub fn lookup(handle: u32, required: u32) -> Option<(u32, u64, u32)> {
    if handle == 0 {
        return None;
    }
    let (table, index, generation) = split_handle(handle);
    if table >= MAX_TABLES || index >= SLOTS_PER_TABLE {
        return None;
    }
    let s = &tables_ref()[table][index];
    if !s.occupied || s.generation != generation {
        return None;
    }
    if (s.rights & required) != required {
        return None;
    }
    Some((s.obj_type, s.object_id, s.rights))
}

pub fn rights_of(handle: u32) -> Option<u32> {
    lookup(handle, 0).map(|(_, _, rights)| rights)
}

/// Mint a new handle in the same table with rights ⊆ source rights.
/// Requires DUPLICATE on the source.
pub fn duplicate(handle: u32, new_rights: u32) -> Option<u32> {
    let (obj_type, object_id, rights) = lookup(handle, RIGHT_DUPLICATE)?;
    if (new_rights & !rights) != 0 || (new_rights & RIGHTS_ALL) != new_rights {
        return None;
    }
    let (table, _, _) = split_handle(handle);
    create(table as u32, obj_type, object_id, new_rights)
}

/// Move a handle to another table. Requires TRANSFER on the source;
/// the source handle is invalidated. Rights may be narrowed.
pub fn transfer(handle: u32, dest_table: u32, new_rights: u32) -> Option<u32> {
    let (obj_type, object_id, rights) = lookup(handle, RIGHT_TRANSFER)?;
    if (new_rights & !rights) != 0 || (new_rights & RIGHTS_ALL) != new_rights {
        return None;
    }
    let moved = create(dest_table, obj_type, object_id, new_rights)?;
    invalidate(handle);
    Some(moved)
}

fn invalidate(handle: u32) -> bool {
    if lookup(handle, 0).is_none() {
        return false;
    }
    let (table, index, _) = split_handle(handle);
    let s = &mut tables()[table][index];
    s.occupied = false;
    s.obj_type = OBJ_NONE;
    s.object_id = 0;
    s.rights = 0;
    true
}

/// Invalidate a handle ("close" for the holder). Stale copies of the
/// same handle value fail lookup thereafter (generation no longer
/// matches once the slot is reused; while empty, occupied=false).
pub fn close(handle: u32) -> bool {
    invalidate(handle)
}

/// Alias of close with capability vocabulary (owner revokes all aliases
/// only when every duplicated handle is also closed in v1; per-object
/// revocation sweeping is a documented follow-up).
pub fn revoke(handle: u32) -> bool {
    invalidate(handle)
}

pub fn count(table: u32) -> usize {
    let table = table as usize;
    if table >= MAX_TABLES {
        return 0;
    }
    tables_ref()[table].iter().filter(|s| s.occupied).count()
}

/* ---- C ABI (for the syscall layer; user-pointer validation is the
 * caller's job, exactly as for the rest of the Rust service layer) ---- */

#[no_mangle]
pub extern "C" fn qnu_caps_init() -> i32 {
    init();
    0
}

#[no_mangle]
pub extern "C" fn qnu_caps_create(
    table: u32,
    obj_type: u32,
    object_id: u64,
    rights: u32,
) -> u32 {
    create(table, obj_type, object_id, rights).unwrap_or(0)
}

/// 0 if the handle is valid and carries `required`, else -9 (EBADF).
#[no_mangle]
pub extern "C" fn qnu_caps_check(handle: u32, required: u32) -> i32 {
    if lookup(handle, required).is_some() {
        0
    } else {
        -9
    }
}

#[no_mangle]
pub extern "C" fn qnu_caps_duplicate(handle: u32, new_rights: u32) -> u32 {
    duplicate(handle, new_rights).unwrap_or(0)
}

#[no_mangle]
pub extern "C" fn qnu_caps_transfer(handle: u32, dest_table: u32, new_rights: u32) -> u32 {
    transfer(handle, dest_table, new_rights).unwrap_or(0)
}

#[no_mangle]
pub extern "C" fn qnu_caps_close(handle: u32) -> i32 {
    if close(handle) {
        0
    } else {
        -9
    }
}

#[no_mangle]
pub extern "C" fn qnu_caps_count(table: u32) -> i32 {
    count(table) as i32
}
