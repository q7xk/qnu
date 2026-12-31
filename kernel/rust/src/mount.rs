// kernel/rust/src/mount.rs: defines mount_add, mount_lookup, mount_list.
const MAX_MOUNT: usize = 16;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct Mount {
    pub source: [u8; 16],
    pub target: [u8; 64],
    pub fstype: [u8; 16],
    pub first_lba: u64,
}

impl Mount {
    const fn empty() -> Self {
        Self {
            source: [0; 16],
            target: [0; 64],
            fstype: [0; 16],
            first_lba: 0,
        }
    }
}

static mut MOUNTS: [Mount; MAX_MOUNT] = [Mount::empty(); MAX_MOUNT];
static mut COUNT: usize = 0;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
}

unsafe fn copy_cstr(dst: &mut [u8], src: *const u8) {
    let max = dst.len().saturating_sub(1);
    let mut i = 0usize;
    while i < max && *src.add(i) != 0 {
        dst[i] = *src.add(i);
        i += 1;
    }
    dst[i] = 0;
}

unsafe fn cstr_eq(a: &[u8], b: *const u8) -> bool {
    let mut i = 0usize;
    while i < a.len() {
        let cb = *b.add(i);
        if a[i] != cb {
            return false;
        }
        if a[i] == 0 {
            return true;
        }
        i += 1;
    }
    false
}

#[no_mangle]
pub unsafe extern "C" fn mount_add(
    source: *const u8,
    target: *const u8,
    fstype: *const u8,
    first_lba: u64,
) -> i32 {
    if COUNT >= MAX_MOUNT || source.is_null() || target.is_null() || fstype.is_null() {
        return -1;
    }
    let m = &mut MOUNTS[COUNT];
    COUNT += 1;
    copy_cstr(&mut m.source, source);
    copy_cstr(&mut m.target, target);
    copy_cstr(&mut m.fstype, fstype);
    m.first_lba = first_lba;
    log_printf(
        b"[mount] %s on %s type %s\n\0".as_ptr(),
        source,
        target,
        fstype,
    );
    0
}

#[no_mangle]
pub unsafe extern "C" fn mount_lookup(target: *const u8) -> *mut Mount {
    if target.is_null() {
        return core::ptr::null_mut();
    }
    for i in 0..COUNT {
        if cstr_eq(&MOUNTS[i].target, target) {
            return &mut MOUNTS[i] as *mut Mount;
        }
    }
    core::ptr::null_mut()
}

#[no_mangle]
pub unsafe extern "C" fn mount_remove(target: *const u8) -> i32 {
    if target.is_null() {
        return -1;
    }
    for i in 0..COUNT {
        if cstr_eq(&MOUNTS[i].target, target) {
            for j in i + 1..COUNT {
                MOUNTS[j - 1] = MOUNTS[j];
            }
            COUNT -= 1;
            MOUNTS[COUNT] = Mount::empty();
            return 0;
        }
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn mount_list() {
    for i in 0..COUNT {
        log_printf(
            b"%s on %s type %s\n\0".as_ptr(),
            MOUNTS[i].source.as_ptr(),
            MOUNTS[i].target.as_ptr(),
            MOUNTS[i].fstype.as_ptr(),
        );
    }
}
