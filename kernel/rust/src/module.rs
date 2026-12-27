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
