// kernel/rust/src/selftest.rs: in-kernel self-test harness (test_spinlock, test_pmm_basic, test_heap_basic).
use crate::abi::Sysinfo;
use crate::devfs::{devfs_read, devfs_write};
use crate::timer::{timer_active_count, timer_after_ms, timer_cancel, timer_uptime_ms, qnu_sysinfo};
use core::ffi::c_void;
use core::sync::atomic::{AtomicU32, Ordering};

extern "C" {
    fn pmm_alloc_page() -> *mut c_void;
    fn pmm_free_page(p: *mut c_void);
    fn kmalloc(size: usize) -> *mut u8;
    fn kfree(p: *mut u8);
    fn vfs_create(path: *const u8, node_type: u32) -> *mut c_void;
    fn vfs_read(n: *mut c_void, off: u64, buf: *mut c_void, len: u64) -> i32;
    fn vfs_write(n: *mut c_void, off: u64, buf: *const c_void, len: u64) -> i32;
    fn vfs_checksum(n: *mut c_void) -> u32;
    fn log_write(s: *const u8);
}

unsafe fn spin_trylock(l: *mut u32) -> bool {
    let a = &*(l as *const AtomicU32);
    a.compare_exchange(0, 1, Ordering::Acquire, Ordering::Relaxed).is_ok()
}

unsafe fn spin_unlock(l: *mut u32) {
    let a = &*(l as *const AtomicU32);
    a.store(0, Ordering::Release);
}

unsafe fn test_spinlock() -> i32 {
    let mut lock: u32 = 0;
    if !spin_trylock(&mut lock) {
        return -1;
    }
    if spin_trylock(&mut lock) {
        return -1;
    }
    spin_unlock(&mut lock);
    if !spin_trylock(&mut lock) {
        return -1;
    }
    spin_unlock(&mut lock);
    0
}

unsafe fn test_pmm_basic() -> i32 {
    let p1 = pmm_alloc_page();
    let p2 = pmm_alloc_page();
    if p1.is_null() || p2.is_null() || p1 == p2 {
        return -1;
    }
    pmm_free_page(p1);
    pmm_free_page(p2);
    0
}

unsafe fn test_heap_basic() -> i32 {
    let a = kmalloc(128);
    let b = kmalloc(256);
    if a.is_null() || b.is_null() || a == b {
        return -1;
    }
    let mut i: usize = 0;
    while i < 128 {
        *a.add(i) = i as u8;
        i += 1;
    }
    i = 0;
    while i < 128 {
        if *a.add(i) != i as u8 {
            return -1;
        }
        i += 1;
    }
    kfree(a);
    kfree(b);
    0
}

unsafe fn test_vfs_ramfs() -> i32 {
    let n = vfs_create(b"/selftest.txt\0".as_ptr(), 1);
    if n.is_null() {
        return -1;
    }
    let msg = b"QNU-VFS-OK";
    if vfs_write(n, 0, msg.as_ptr() as *const c_void, 10) != 10 {
        return -1;
    }
    let mut buf = [0u8; 16];
    if vfs_read(n, 0, buf.as_mut_ptr() as *mut c_void, 10) != 10 {
        return -1;
    }
    let mut i: usize = 0;
    while i < 10 {
        if buf[i] != msg[i] {
            return -1;
        }
        i += 1;
    }
    if vfs_checksum(n) == 0 {
        return -1;
    }
    0
}

unsafe fn test_timer() -> i32 {
    if timer_active_count() == 0 {
        return -1;
    }
    let id = timer_after_ms(1000, 0, None, core::ptr::null_mut());
    if id >= 0 {
        return -1;
    }
    let id = timer_after_ms(1000, 0, Some(dummy_timer_cb), core::ptr::null_mut());
    if id < 0 || timer_cancel(id) != 0 {
        return -1;
    }
    let _ = timer_uptime_ms();
    0
}

unsafe extern "C" fn dummy_timer_cb(_arg: *mut c_void) {}

unsafe fn test_sysinfo() -> i32 {
    let mut info: Sysinfo = core::mem::zeroed();
    if qnu_sysinfo(&mut info) != 0 {
        return -1;
    }
    if info.totalram == 0 || info.mem_unit != 1 || info.uptime < 0 {
        return -1;
    }
    0
}

unsafe fn test_devfs() -> i32 {
    let mut buf = [0u8; 8];
    if devfs_read(b"null\0".as_ptr(), 4, buf.as_mut_ptr(), buf.len(), 0) != 0 {
        return -1;
    }
    if devfs_write(b"zero\0".as_ptr(), 4, buf.as_ptr(), buf.len(), 0) != 8 {
        return -1;
    }
    if devfs_read(b"zero\0".as_ptr(), 4, buf.as_mut_ptr(), buf.len(), 0) != 8 {
        return -1;
    }
    if buf.iter().any(|&c| c != 0) {
        return -1;
    }
    if devfs_read(b"proc\0".as_ptr(), 4, buf.as_mut_ptr(), buf.len(), 0) != -2 {
        return -1;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn selftest_run_all() -> i32 {
    let mut fails: i32 = 0;
    if test_spinlock() < 0 {
        log_write(b"[TEST] spinlock: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] spinlock: PASS\n\0".as_ptr());
    }

    if test_pmm_basic() < 0 {
        log_write(b"[TEST] pmm_basic: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] pmm_basic: PASS\n\0".as_ptr());
    }

    if test_heap_basic() < 0 {
        log_write(b"[TEST] heap_basic: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] heap_basic: PASS\n\0".as_ptr());
    }

    if test_vfs_ramfs() < 0 {
        log_write(b"[TEST] vfs_ramfs: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] vfs_ramfs: PASS\n\0".as_ptr());
    }

    if test_timer() < 0 {
        log_write(b"[TEST] timer: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] timer: PASS\n\0".as_ptr());
    }

    if test_sysinfo() < 0 {
        log_write(b"[TEST] sysinfo: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] sysinfo: PASS\n\0".as_ptr());
    }

    if test_devfs() < 0 {
        log_write(b"[TEST] devfs: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] devfs: PASS\n\0".as_ptr());
    }

    if !crate::tables::verify_kat() {
        log_write(b"[TEST] tables_kat: FAIL\n\0".as_ptr());
        fails += 1;
    } else {
        log_write(b"[TEST] tables_kat: PASS\n\0".as_ptr());
    }

    fails
}
