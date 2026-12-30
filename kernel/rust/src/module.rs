// kernel/rust/src/module.rs: kernel module registry (module_register, modules_init).
use core::ffi::c_int;
use core::ptr;

const MAX_MODS: usize = 32;

#[repr(C)]
#[derive(Copy, Clone)]
struct Kmod {
    name: *const u8,
    desc: *const u8,
    init: Option<unsafe extern "C" fn() -> c_int>,
}

static mut MODS: [Kmod; MAX_MODS] = [Kmod {
    name: ptr::null(),
    desc: ptr::null(),
    init: None,
}; MAX_MODS];
static mut MOD_COUNT: i32 = 0;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
    fn log_ok(msg: *const u8);
}

#[no_mangle]
pub unsafe extern "C" fn module_register(
    name: *const u8,
    desc: *const u8,
    init: Option<unsafe extern "C" fn() -> c_int>,
) -> i32 {
    if MOD_COUNT >= MAX_MODS as i32 {
        return -1;
    }
    MODS[MOD_COUNT as usize] = Kmod { name, desc, init };
    MOD_COUNT += 1;
    0
}

#[no_mangle]
pub unsafe extern "C" fn modules_init() {
    let mut i: i32 = 0;
    while i < MOD_COUNT {
        let m = MODS[i as usize];
        if let Some(f) = m.init {
            let _ = f();
        }
        log_printf(b"[mod] %s: %s\n\0".as_ptr(), m.name, m.desc);
        i += 1;
    }
    log_ok(b"Module registry initialized\0".as_ptr());
}

unsafe fn cstr_eq(a: *const u8, b: *const u8) -> bool {
    if a.is_null() || b.is_null() {
        return false;
    }
    let mut i: usize = 0;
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
pub unsafe extern "C" fn module_count() -> i32 {
    MOD_COUNT
}

#[no_mangle]
pub unsafe extern "C" fn module_name(idx: i32) -> *const u8 {
    if idx < 0 || idx >= MOD_COUNT {
        return ptr::null();
    }
    MODS[idx as usize].name
}

#[no_mangle]
pub unsafe extern "C" fn module_is_loaded(name: *const u8) -> bool {
    let mut i: i32 = 0;
    while i < MOD_COUNT {
        if cstr_eq(MODS[i as usize].name, name) {
            return true;
        }
        i += 1;
    }
    false
}

#[no_mangle]
pub unsafe extern "C" fn module_unregister(name: *const u8) -> i32 {
    let mut i: i32 = 0;
    while i < MOD_COUNT {
        if cstr_eq(MODS[i as usize].name, name) {
            let mut j = i;
            while j + 1 < MOD_COUNT {
                MODS[j as usize] = MODS[(j + 1) as usize];
                j += 1;
            }
            MOD_COUNT -= 1;
            return 0;
        }
        i += 1;
    }
    -1
}
