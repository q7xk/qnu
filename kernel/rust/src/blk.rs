// kernel/rust/src/blk.rs: defines blk_count, blk_register, blk_get.
use core::ffi::c_void;

pub const BLK_SECTOR: usize = 512;
const MAX_BLK: usize = 8;

#[repr(C)]
pub struct BlkDev {
    pub name: [u8; 16],
    pub sectors: u64,
    pub read: Option<unsafe extern "C" fn(*mut BlkDev, u64, u32, *mut c_void) -> i32>,
    pub write: Option<unsafe extern "C" fn(*mut BlkDev, u64, u32, *const c_void) -> i32>,
    pub priv_data: *mut c_void,
}

pub type BlkAsyncCb = Option<unsafe extern "C" fn(i32, *mut c_void)>;

extern "C" {
    fn log_ok(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

static mut DEVS: [*mut BlkDev; MAX_BLK] = [core::ptr::null_mut(); MAX_BLK];
static mut COUNT: usize = 0;

unsafe fn cstr_eq(a: *const u8, b: *const u8) -> bool {
    let mut i = 0usize;
    loop {
        let ca = *a.add(i);
        let cb = *b.add(i);
        if ca != cb {
            return false;
        }
        if ca == 0 {
            return true;
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn blk_count() -> i32 {
    COUNT as i32
}

#[no_mangle]
pub unsafe extern "C" fn blk_at(idx: i32) -> *mut BlkDev {
    if idx < 0 || idx as usize >= COUNT {
        return core::ptr::null_mut();
    }
    DEVS[idx as usize]
}

#[no_mangle]
pub unsafe extern "C" fn blk_register(dev: *mut BlkDev) -> i32 {
    if dev.is_null() || COUNT >= MAX_BLK {
        return -1;
    }
    DEVS[COUNT] = dev;
    COUNT += 1;
    log_printf(
        b"[blk] registered %s sectors=%lu\n\0".as_ptr(),
        (*dev).name.as_ptr(),
        (*dev).sectors,
    );
    0
}

#[no_mangle]
pub unsafe extern "C" fn blk_get(name: *const u8) -> *mut BlkDev {
    if name.is_null() {
        return core::ptr::null_mut();
    }
    for i in 0..COUNT {
        let d = DEVS[i];
        if !d.is_null() && cstr_eq((*d).name.as_ptr(), name) {
            return d;
        }
    }
    core::ptr::null_mut()
}

#[no_mangle]
pub unsafe extern "C" fn blk_read(name: *const u8, lba: u64, count: u32, buf: *mut c_void) -> i32 {
    let d = blk_get(name);
    if d.is_null() {
        return -1;
    }
    match (*d).read {
        Some(f) => f(d, lba, count, buf),
        None => -1,
    }
}

#[no_mangle]
pub unsafe extern "C" fn blk_init() {
    log_ok(b"Block layer initialized\0".as_ptr());
}

#[no_mangle]
pub unsafe extern "C" fn blk_read_async(
    name: *const u8,
    lba: u64,
    count: u32,
    buf: *mut c_void,
    cb: BlkAsyncCb,
    arg: *mut c_void,
) -> i32 {
    let r = blk_read(name, lba, count, buf);
    if let Some(f) = cb {
        f(r, arg);
    }
    r
}
