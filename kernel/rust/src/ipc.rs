//! Inter-process communication objects for QNU: bidirectional message
//! channels and signal/message ports.
//!
//! Clean-room design inspired by the *concepts* of Mach ports, the BSD
//! socketpair/pipe pair, and Zircon channels/ports — written from
//! scratch for QNU in Rust. No code is copied from XNU, Fuchsia, Linux,
//! or any BSD; see docs/MODULES_RUST.md.
//!
//! Model (v1):
//! - A *channel* is a connected pair of endpoints. Each endpoint names
//!   one side; `send` on side A enqueues into B's inbound queue and
//!   vice versa. Queues are bounded ring buffers (no allocation).
//! - A *port* is a one-way message queue plus a signal bitmask that
//!   producers set and consumers poll (`port_wait` semantics without
//!   blocking — callers integrate with poll/select later).
//! - Every operation checks the caller's capability handle
//!   (`crate::caps`): object type, READ/WRITE rights. Handles are the
//!   only way to name an endpoint/port.
//! - Endpoint handles must be duplicated/closed through this module
//!   (`channel_dup`/`channel_close`) so per-side reference counts — and
//!   therefore peer-closed detection — stay accurate. Duplicating via
//!   the raw caps API bypasses refcounting and is a documented v1
//!   limitation; `channel_close` is the only correct close path.
//! - Non-blocking v1: empty/full queues return `WouldBlock`/`Full`
//!   (mapped to EAGAIN/ENOSPC at the C ABI). Blocking integration with
//!   the scheduler (sleep/wake on send/recv) is the next step.

use crate::caps;

pub const MAX_PAYLOAD: usize = 64;
pub const CHANNEL_QUEUE: usize = 8;
pub const MAX_CHANNELS: usize = 8;
pub const PORT_QUEUE: usize = 16;
pub const MAX_PORTS: usize = 8;

#[derive(Copy, Clone, PartialEq, Eq, Debug)]
pub enum IpcError {
    InvalidHandle,
    WrongType,
    AccessDenied,
    WouldBlock,
    Full,
    TooLarge,
    Closed,
    NoResources,
}

impl IpcError {
    pub fn errno(self) -> i32 {
        match self {
            IpcError::InvalidHandle => -9,      // EBADF
            IpcError::WrongType => -22,         // EINVAL
            IpcError::AccessDenied => -13,      // EACCES
            IpcError::WouldBlock => -11,        // EAGAIN
            IpcError::Full => -28,              // ENOSPC
            IpcError::TooLarge => -90,          // EMSGSIZE
            IpcError::Closed => -32,            // EPIPE
            IpcError::NoResources => -12,       // ENOMEM
        }
    }
}

#[derive(Copy, Clone)]
struct Message {
    len: u8,
    data: [u8; MAX_PAYLOAD],
}

#[derive(Copy, Clone)]
struct Queue {
    msgs: [Message; PORT_QUEUE],
    head: usize,
    count: usize,
    cap: usize,
}

impl Queue {
    const EMPTY: Queue = Queue {
        msgs: [Message {
            len: 0,
            data: [0; MAX_PAYLOAD],
        }; PORT_QUEUE],
        head: 0,
        count: 0,
        cap: CHANNEL_QUEUE,
    };

    fn with_cap(cap: usize) -> Queue {
        Queue {
            cap,
            ..Queue::EMPTY
        }
    }

    fn push(&mut self, data: &[u8]) -> Result<(), IpcError> {
        if data.len() > MAX_PAYLOAD {
            return Err(IpcError::TooLarge);
        }
        if self.count >= self.cap {
            return Err(IpcError::Full);
        }
        let tail = (self.head + self.count) % PORT_QUEUE;
        self.msgs[tail].len = data.len() as u8;
        self.msgs[tail].data[..data.len()].copy_from_slice(data);
        self.count += 1;
        Ok(())
    }

    fn pop(&mut self, out: &mut [u8]) -> Result<usize, IpcError> {
        if self.count == 0 {
            return Err(IpcError::WouldBlock);
        }
        let m = &self.msgs[self.head];
        let n = core::cmp::min(m.len as usize, out.len());
        out[..n].copy_from_slice(&m.data[..n]);
        self.head = (self.head + 1) % PORT_QUEUE;
        self.count -= 1;
        Ok(m.len as usize)
    }

    fn clear(&mut self) {
        self.head = 0;
        self.count = 0;
    }
}

#[derive(Copy, Clone)]
struct Channel {
    in_use: bool,
    // queues[side] holds messages *arriving at* that side.
    queues: [Queue; 2],
    endpoint_refs: [u32; 2],
}

#[derive(Copy, Clone)]
struct Port {
    in_use: bool,
    queue: Queue,
    signals: u32,
}

static mut CHANNELS: [Channel; MAX_CHANNELS] = [Channel {
    in_use: false,
    queues: [Queue::EMPTY, Queue::EMPTY],
    endpoint_refs: [0, 0],
}; MAX_CHANNELS];

static mut PORTS: [Port; MAX_PORTS] = [Port {
    in_use: false,
    queue: Queue::EMPTY,
    signals: 0,
}; MAX_PORTS];

/// Single unsafe access points (see caps.rs for the locking rationale).
fn channels_mut() -> &'static mut [Channel; MAX_CHANNELS] {
    unsafe { &mut *core::ptr::addr_of_mut!(CHANNELS) }
}

fn ports_mut() -> &'static mut [Port; MAX_PORTS] {
    unsafe { &mut *core::ptr::addr_of_mut!(PORTS) }
}

pub fn init() {
    for c in channels_mut().iter_mut() {
        *c = Channel {
            in_use: false,
            queues: [Queue::EMPTY, Queue::EMPTY],
            endpoint_refs: [0, 0],
        };
    }
    for p in ports_mut().iter_mut() {
        *p = Port {
            in_use: false,
            queue: Queue::EMPTY,
            signals: 0,
        };
    }
}

fn channel_slot(object_id: u64) -> Option<(usize, usize)> {
    let idx = (object_id >> 8) as usize;
    let side = (object_id & 0xFF) as usize;
    if idx < MAX_CHANNELS && side < 2 && channels_mut()[idx].in_use {
        Some((idx, side))
    } else {
        None
    }
}

fn lookup_channel(handle: u32, required: u32) -> Result<(usize, usize), IpcError> {
    let (obj_type, object_id, _) = caps::lookup(handle, required).ok_or_else(|| {
        // Distinguish "no such handle" from "handle lacks rights" weakly:
        // rights_of succeeds for a valid handle missing the rights.
        if caps::rights_of(handle).is_some() {
            IpcError::AccessDenied
        } else {
            IpcError::InvalidHandle
        }
    })?;
    if obj_type != caps::OBJ_CHANNEL {
        return Err(IpcError::WrongType);
    }
    channel_slot(object_id).ok_or(IpcError::Closed)
}

/// Create a connected channel pair in `table`. Returns both endpoint
/// handles; endpoints start with READ|WRITE|DUPLICATE|TRANSFER.
pub fn channel_create(table: u32) -> Result<(u32, u32), IpcError> {
    let mut slot = None;
    for (i, c) in channels_mut().iter_mut().enumerate() {
        if !c.in_use {
            slot = Some(i);
            break;
        }
    }
    let idx = slot.ok_or(IpcError::NoResources)?;
    channels_mut()[idx] = Channel {
        in_use: true,
        queues: [Queue::EMPTY, Queue::EMPTY],
        endpoint_refs: [1, 1],
    };
    let rights = caps::RIGHT_READ
        | caps::RIGHT_WRITE
        | caps::RIGHT_DUPLICATE
        | caps::RIGHT_TRANSFER;
    let base = (idx as u64) << 8;
    let a = caps::create(table, caps::OBJ_CHANNEL, base, rights);
    let b = caps::create(table, caps::OBJ_CHANNEL, base | 1, rights);
    match (a, b) {
        (Some(a), Some(b)) => Ok((a, b)),
        _ => {
            // Roll back: caps table full must not leak the channel slot.
            if let Some(h) = a {
                caps::close(h);
            }
            if let Some(h) = b {
                caps::close(h);
            }
            channels_mut()[idx].in_use = false;
            Err(IpcError::NoResources)
        }
    }
}

pub fn channel_send(handle: u32, data: &[u8]) -> Result<usize, IpcError> {
    let (idx, side) = lookup_channel(handle, caps::RIGHT_WRITE)?;
    channels_mut()[idx].queues[1 - side].push(data)?;
    Ok(data.len())
}

pub fn channel_recv(handle: u32, out: &mut [u8]) -> Result<usize, IpcError> {
    let (idx, side) = lookup_channel(handle, caps::RIGHT_READ)?;
    match channels_mut()[idx].queues[side].pop(out) {
        Ok(n) => Ok(n),
        Err(IpcError::WouldBlock) => {
            if channels_mut()[idx].endpoint_refs[1 - side] == 0 {
                Err(IpcError::Closed)
            } else {
                Err(IpcError::WouldBlock)
            }
        }
        Err(e) => Err(e),
    }
}

/// Duplicate an endpoint handle (subset of rights), tracking the
/// per-side reference so peer-close stays accurate.
pub fn channel_dup(handle: u32, new_rights: u32) -> Result<u32, IpcError> {
    let (idx, side) = lookup_channel(handle, caps::RIGHT_DUPLICATE)?;
    let dup = caps::duplicate(handle, new_rights).ok_or(IpcError::AccessDenied)?;
    channels_mut()[idx].endpoint_refs[side] += 1;
    Ok(dup)
}

/// Close an endpoint handle through the IPC layer (refcount-aware).
/// The channel slot is freed when both sides reach zero references.
pub fn channel_close(handle: u32) -> Result<(), IpcError> {
    let (idx, side) = lookup_channel(handle, 0)?;
    if !caps::close(handle) {
        return Err(IpcError::InvalidHandle);
    }
    channels_mut()[idx].endpoint_refs[side] = channels_mut()[idx].endpoint_refs[side].saturating_sub(1);
    if channels_mut()[idx].endpoint_refs == [0, 0] {
        channels_mut()[idx].in_use = false;
        channels_mut()[idx].queues[0].clear();
        channels_mut()[idx].queues[1].clear();
    }
    Ok(())
}

fn port_slot(object_id: u64) -> Option<usize> {
    let idx = object_id as usize;
    if idx < MAX_PORTS && ports_mut()[idx].in_use {
        Some(idx)
    } else {
        None
    }
}

fn lookup_port(handle: u32, required: u32) -> Result<usize, IpcError> {
    let (obj_type, object_id, _) = caps::lookup(handle, required).ok_or_else(|| {
        if caps::rights_of(handle).is_some() {
            IpcError::AccessDenied
        } else {
            IpcError::InvalidHandle
        }
    })?;
    if obj_type != caps::OBJ_PORT {
        return Err(IpcError::WrongType);
    }
    port_slot(object_id).ok_or(IpcError::Closed)
}

pub fn port_create(table: u32) -> Result<u32, IpcError> {
    let mut slot = None;
    for (i, p) in ports_mut().iter_mut().enumerate() {
        if !p.in_use {
            slot = Some(i);
            break;
        }
    }
    let idx = slot.ok_or(IpcError::NoResources)?;
    ports_mut()[idx] = Port {
        in_use: true,
        queue: Queue::with_cap(PORT_QUEUE),
        signals: 0,
    };
    let rights = caps::RIGHT_READ
        | caps::RIGHT_WRITE
        | caps::RIGHT_DUPLICATE
        | caps::RIGHT_TRANSFER;
    match caps::create(table, caps::OBJ_PORT, idx as u64, rights) {
        Some(h) => Ok(h),
        None => {
            ports_mut()[idx].in_use = false;
            Err(IpcError::NoResources)
        }
    }
}

pub fn port_send(handle: u32, data: &[u8]) -> Result<usize, IpcError> {
    let idx = lookup_port(handle, caps::RIGHT_WRITE)?;
    ports_mut()[idx].queue.push(data)?;
    Ok(data.len())
}

pub fn port_recv(handle: u32, out: &mut [u8]) -> Result<usize, IpcError> {
    let idx = lookup_port(handle, caps::RIGHT_READ)?;
    ports_mut()[idx].queue.pop(out)
}

/// OR `bits` into the port's signal mask (producer side, WRITE right).
pub fn port_signal(handle: u32, bits: u32) -> Result<(), IpcError> {
    let idx = lookup_port(handle, caps::RIGHT_WRITE)?;
    ports_mut()[idx].signals |= bits;
    Ok(())
}

/// Return `bits` currently set, clearing them (consumer side, READ).
pub fn port_wait_clear(handle: u32) -> Result<u32, IpcError> {
    let idx = lookup_port(handle, caps::RIGHT_READ)?;
    let bits = ports_mut()[idx].signals;
    ports_mut()[idx].signals = 0;
    Ok(bits)
}

pub fn port_close(handle: u32) -> Result<(), IpcError> {
    let idx = lookup_port(handle, 0)?;
    if !caps::close(handle) {
        return Err(IpcError::InvalidHandle);
    }
    ports_mut()[idx].in_use = false;
    ports_mut()[idx].queue.clear();
    ports_mut()[idx].signals = 0;
    Ok(())
}

/* ---- boot-time selftest: exercises caps + ipc end to end.
 * Returns 0 on success, or a negative stage number on failure so the
 * boot log identifies where it broke. Runs in rust_kernel_init. ---- */
pub fn selftest() -> i32 {
    // Stage 1: channel create + send/recv both directions.
    let (a, b) = match channel_create(0) {
        Ok(p) => p,
        Err(_) => return -1,
    };
    if channel_send(a, b"hello").is_err() || channel_send(b, b"back!").is_err() {
        return -2;
    }
    let mut buf = [0u8; MAX_PAYLOAD];
    match channel_recv(b, &mut buf) {
        Ok(5) if &buf[..5] == b"hello" => {}
        _ => return -3,
    }
    match channel_recv(a, &mut buf) {
        Ok(5) if &buf[..5] == b"back!" => {}
        _ => return -4,
    }
    // Stage 2: empty recv is WouldBlock, not Closed (peer still open).
    if channel_recv(a, &mut buf) != Err(IpcError::WouldBlock) {
        return -5;
    }
    // Stage 3: rights subsetting — a READ-only dup cannot send.
    let ro = match channel_dup(a, caps::RIGHT_READ) {
        Ok(h) => h,
        Err(_) => return -6,
    };
    if channel_send(ro, b"x") != Err(IpcError::AccessDenied) {
        return -7;
    }
    // Stage 4: stale handle after close is rejected (generation check).
    if channel_close(ro).is_err() || channel_recv(ro, &mut buf).is_ok() {
        return -8;
    }
    // Stage 5: peer-close detection after both A-side handles gone.
    if channel_close(a).is_err() {
        return -9;
    }
    if channel_recv(b, &mut buf) != Err(IpcError::Closed) {
        return -10;
    }
    if channel_close(b).is_err() {
        return -11;
    }
    // Stage 6: port message + signal round-trip.
    let p = match port_create(0) {
        Ok(h) => h,
        Err(_) => return -12,
    };
    if port_send(p, b"sig").is_err() || port_signal(p, 0x4).is_err() {
        return -13;
    }
    match port_recv(p, &mut buf) {
        Ok(3) if &buf[..3] == b"sig" => {}
        _ => return -14,
    }
    match port_wait_clear(p) {
        Ok(0x4) => {}
        _ => return -15,
    }
    if port_close(p).is_err() {
        return -16;
    }
    0
}

/* ---- C ABI (pointer validation is the syscall layer's job) ---- */

#[no_mangle]
pub extern "C" fn qnu_ipc_init() -> i32 {
    init();
    0
}

#[no_mangle]
pub extern "C" fn qnu_ipc_channel_create(table: u32, out_a: *mut u32, out_b: *mut u32) -> i32 {
    if out_a.is_null() || out_b.is_null() {
        return -14;
    }
    match channel_create(table) {
        Ok((a, b)) => {
            unsafe {
                core::ptr::write(out_a, a);
                core::ptr::write(out_b, b);
            }
            0
        }
        Err(e) => e.errno(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn qnu_ipc_send(handle: u32, ptr: *const u8, len: usize) -> i64 {
    if ptr.is_null() && len > 0 {
        return -14;
    }
    let data = if len == 0 {
        &[][..]
    } else {
        core::slice::from_raw_parts(ptr, len)
    };
    match channel_send(handle, data) {
        Ok(n) => n as i64,
        Err(e) => e.errno() as i64,
    }
}

#[no_mangle]
pub unsafe extern "C" fn qnu_ipc_recv(handle: u32, ptr: *mut u8, len: usize) -> i64 {
    if ptr.is_null() && len > 0 {
        return -14;
    }
    let out = if len == 0 {
        &mut [][..]
    } else {
        core::slice::from_raw_parts_mut(ptr, len)
    };
    match channel_recv(handle, out) {
        Ok(n) => n as i64,
        Err(e) => e.errno() as i64,
    }
}

#[no_mangle]
pub extern "C" fn qnu_ipc_close(handle: u32) -> i32 {
    match channel_close(handle) {
        Ok(()) => 0,
        Err(e) => e.errno(),
    }
}

#[no_mangle]
pub extern "C" fn qnu_ipc_port_create(table: u32, out: *mut u32) -> i32 {
    if out.is_null() {
        return -14;
    }
    match port_create(table) {
        Ok(h) => {
            unsafe { core::ptr::write(out, h) };
            0
        }
        Err(e) => e.errno(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn qnu_ipc_port_send(handle: u32, ptr: *const u8, len: usize) -> i64 {
    if ptr.is_null() && len > 0 {
        return -14;
    }
    let data = if len == 0 {
        &[][..]
    } else {
        core::slice::from_raw_parts(ptr, len)
    };
    match port_send(handle, data) {
        Ok(n) => n as i64,
        Err(e) => e.errno() as i64,
    }
}

#[no_mangle]
pub unsafe extern "C" fn qnu_ipc_port_recv(handle: u32, ptr: *mut u8, len: usize) -> i64 {
    if ptr.is_null() && len > 0 {
        return -14;
    }
    let out = if len == 0 {
        &mut [][..]
    } else {
        core::slice::from_raw_parts_mut(ptr, len)
    };
    match port_recv(handle, out) {
        Ok(n) => n as i64,
        Err(e) => e.errno() as i64,
    }
}

#[no_mangle]
pub extern "C" fn qnu_ipc_port_signal(handle: u32, bits: u32) -> i32 {
    match port_signal(handle, bits) {
        Ok(()) => 0,
        Err(e) => e.errno(),
    }
}

#[no_mangle]
pub extern "C" fn qnu_ipc_port_wait_clear(handle: u32) -> i64 {
    match port_wait_clear(handle) {
        Ok(bits) => bits as i64,
        Err(e) => e.errno() as i64,
    }
}

#[no_mangle]
pub extern "C" fn qnu_ipc_port_close(handle: u32) -> i32 {
    match port_close(handle) {
        Ok(()) => 0,
        Err(e) => e.errno(),
    }
}

/// Boot selftest entry: 0 = pass, negative = failing stage.
#[no_mangle]
pub extern "C" fn qnu_ipc_selftest() -> i32 {
    selftest()
}
