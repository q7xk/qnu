// kernel/rust/src/devfs.rs: character device registry for /dev (null, zero, full, random, console, dmesg, rtc, fb0).
use crate::dmesg::{dmesg_read, dmesg_write};
use crate::gfx::{gfx_get_fb, GfxFb};
use crate::random::random_u64;
use crate::rtc::{rtc_read_time, RtcTime};
use crate::vfs::{vfs_create, vfs_lookup, VfsNode, VFS_DEV, VFS_DIR, VFS_FILE};

const MAX_DEVS: usize = 12;

type DevRead = unsafe fn(*mut u8, usize, u64) -> i64;
type DevWrite = unsafe fn(*const u8, usize, u64) -> i64;

#[repr(C)]
#[derive(Copy, Clone)]
struct DevEntry {
    name: [u8; 16],
    major: u32,
    minor: u32,
    read: Option<DevRead>,
    write: Option<DevWrite>,
}

static mut DEVS: [DevEntry; MAX_DEVS] = [DevEntry {
    name: [0; 16],
    major: 0,
    minor: 0,
    read: None,
    write: None,
}; MAX_DEVS];
static mut DEV_COUNT: usize = 0;

extern "C" {
    fn log_write(s: *const u8);
    fn log_ok(msg: *const u8);
}

unsafe fn name_eq(entry: &DevEntry, name: *const u8, len: usize) -> bool {
    if name.is_null() || len == 0 || len > 16 {
        return false;
    }
    let mut i = 0;
    while i < len {
        if entry.name[i] != *name.add(i) {
            return false;
        }
        i += 1;
    }
    entry.name[len] == 0 || len == 16
}

unsafe fn register(
    name: &[u8],
    major: u32,
    minor: u32,
    read: Option<DevRead>,
    write: Option<DevWrite>,
) {
    if DEV_COUNT >= MAX_DEVS {
        return;
    }
    let e = &mut DEVS[DEV_COUNT];
    let mut i = 0;
    while i < 15 && i < name.len() {
        e.name[i] = name[i];
        i += 1;
    }
    e.name[i] = 0;
    e.major = major;
    e.minor = minor;
    e.read = read;
    e.write = write;
    DEV_COUNT += 1;

    let mut path = [0u8; 32];
    path[0] = b'/';
    path[1] = b'd';
    path[2] = b'e';
    path[3] = b'v';
    path[4] = b'/';
    let mut k = 0;
    while k < name.len() && k < 20 {
        path[5 + k] = name[k];
        k += 1;
    }
    path[5 + k] = 0;
    let n = vfs_create(path.as_ptr(), VFS_FILE);
    if !n.is_null() {
        (*n).flags |= VFS_DEV;
    }
}

unsafe fn dev_null_read(_buf: *mut u8, _len: usize, _off: u64) -> i64 {
    0
}
unsafe fn dev_null_write(_buf: *const u8, len: usize, _off: u64) -> i64 {
    len as i64
}
unsafe fn dev_zero_read(buf: *mut u8, len: usize, _off: u64) -> i64 {
    let mut i = 0;
    while i < len {
        *buf.add(i) = 0;
        i += 1;
    }
    len as i64
}
unsafe fn dev_zero_write(_buf: *const u8, len: usize, _off: u64) -> i64 {
    len as i64
}
unsafe fn dev_full_read(buf: *mut u8, len: usize, _off: u64) -> i64 {
    let mut i = 0;
    while i < len {
        *buf.add(i) = 0;
        i += 1;
    }
    len as i64
}
unsafe fn dev_full_write(_buf: *const u8, _len: usize, _off: u64) -> i64 {
    -28 /* ENOSPC */
}
unsafe fn dev_random_read(buf: *mut u8, len: usize, _off: u64) -> i64 {
    let mut i = 0;
    while i < len {
        let v = random_u64();
        let mut k = 0;
        while k < 8 && i < len {
            *buf.add(i) = (v >> (k * 8)) as u8;
            i += 1;
            k += 1;
        }
    }
    len as i64
}
unsafe fn dev_console_write(buf: *const u8, len: usize, _off: u64) -> i64 {
    let mut tmp = [0u8; 256];
    let mut pos = 0usize;
    let mut i = 0usize;
    while i < len {
        if pos + 1 < tmp.len() {
            tmp[pos] = *buf.add(i);
            pos += 1;
        }
        if pos + 1 >= tmp.len() || i + 1 == len {
            tmp[pos] = 0;
            log_write(tmp.as_ptr());
            pos = 0;
        }
        i += 1;
    }
    len as i64
}
unsafe fn dev_dmesg_read(buf: *mut u8, len: usize, _off: u64) -> i64 {
    dmesg_read(buf, len) as i64
}
unsafe fn dev_dmesg_write(buf: *const u8, len: usize, _off: u64) -> i64 {
    dmesg_write(buf, len);
    len as i64
}
unsafe fn dev_rtc_read(buf: *mut u8, len: usize, off: u64) -> i64 {
    if off > 0 || len < 21 {
        return 0;
    }
    let mut t = RtcTime {
        year: 0,
        month: 0,
        day: 0,
        hour: 0,
        minute: 0,
        second: 0,
    };
    rtc_read_time(&mut t);
    let mut out = [0u8; 24];
    let mut p = 0usize;
    let vals = [t.year as u32, t.month as u32, t.day as u32, t.hour as u32, t.minute as u32, t.second as u32];
    let mut i = 0;
    while i < 6 {
        let v = vals[i];
        let mut digits = [0u8; 4];
        let mut n = 0usize;
        if v == 0 {
            digits[n] = b'0';
            n += 1;
        } else {
            let mut x = v;
            while x > 0 && n < 4 {
                digits[n] = b'0' + (x % 10) as u8;
                n += 1;
                x /= 10;
            }
        }
        if i == 0 {
            while n > 0 {
                n -= 1;
                out[p] = digits[n];
                p += 1;
            }
        } else {
            if n < 2 {
                out[p] = b'0';
                p += 1;
            }
            while n > 0 {
                n -= 1;
                out[p] = digits[n];
                p += 1;
            }
        }
        out[p] = if i == 2 { b' ' } else if i < 2 { b'-' } else { b':' };
        p += 1;
        i += 1;
    }
    out[p - 1] = b'\n';
    out[p] = 0;
    let mut k = 0;
    while k < p && k < len {
        *buf.add(k) = out[k];
        k += 1;
    }
    k as i64
}
unsafe fn dev_fb0_read(buf: *mut u8, len: usize, off: u64) -> i64 {
    if off > 0 {
        return 0;
    }
    let fb = gfx_get_fb();
    if fb.is_null() {
        return 0;
    }
    let f: &GfxFb = &*fb;
    let mut line = [0u8; 96];
    let mut p = 0usize;
    let prefix = b"fb0: ";
    let mut i = 0;
    while i < prefix.len() {
        line[p] = prefix[i];
        p += 1;
        i += 1;
    }
    let nums = [f.width as u32, f.height as u32, f.pitch as u32, f.bpp as u32];
    let mut j = 0;
    while j < 4 {
        if j > 0 {
            line[p] = b' ';
            p += 1;
        }
        let mut x = nums[j];
        let mut digits = [0u8; 10];
        let mut n = 0usize;
        if x == 0 {
            digits[n] = b'0';
            n += 1;
        } else {
            while x > 0 && n < 10 {
                digits[n] = b'0' + (x % 10) as u8;
                n += 1;
                x /= 10;
            }
        }
        while n > 0 {
            n -= 1;
            line[p] = digits[n];
            p += 1;
        }
        j += 1;
    }
    line[p] = b'\n';
    p += 1;
    line[p] = 0;
    let mut k = 0;
    while k < p && k < len {
        *buf.add(k) = line[k];
        k += 1;
    }
    k as i64
}

#[no_mangle]
pub unsafe extern "C" fn devfs_init() {
    if DEV_COUNT != 0 {
        return;
    }
    let dir = vfs_lookup(b"/dev\0".as_ptr());
    if dir.is_null() {
        let d = vfs_create(b"/dev\0".as_ptr(), VFS_DIR);
        if !d.is_null() {
            (*d).flags |= VFS_DEV;
        }
    }
    register(b"null\0", 1, 3, Some(dev_null_read), Some(dev_null_write));
    register(b"zero\0", 1, 5, Some(dev_zero_read), Some(dev_zero_write));
    register(b"full\0", 1, 7, Some(dev_full_read), Some(dev_full_write));
    register(b"random\0", 1, 8, Some(dev_random_read), Some(dev_random_write));
    register(b"urandom\0", 1, 9, Some(dev_random_read), Some(dev_random_write));
    register(b"console\0", 5, 1, Some(dev_null_read), Some(dev_console_write));
    register(b"tty\0", 5, 0, Some(dev_null_read), Some(dev_console_write));
    register(b"dmesg\0", 1, 11, Some(dev_dmesg_read), Some(dev_dmesg_write));
    register(b"rtc\0", 10, 135, Some(dev_rtc_read), None);
    register(b"fb0\0", 29, 0, Some(dev_fb0_read), None);
    log_ok(b"Character device registry initialized (/dev)\0".as_ptr());
}

unsafe fn dev_random_write(_buf: *const u8, len: usize, _off: u64) -> i64 {
    len as i64
}

/// Returns -2 when `name` is not a registered character device (caller falls back to VFS).
#[no_mangle]
pub unsafe extern "C" fn devfs_read(
    name: *const u8,
    name_len: usize,
    buf: *mut u8,
    len: usize,
    off: u64,
) -> i64 {
    let mut i = 0;
    while i < DEV_COUNT {
        if name_eq(&DEVS[i], name, name_len) {
            return match DEVS[i].read {
                Some(f) => f(buf, len, off),
                None => -1,
            };
        }
        i += 1;
    }
    -2
}

/// Returns -2 when `name` is not a registered character device (caller falls back to VFS).
#[no_mangle]
pub unsafe extern "C" fn devfs_write(
    name: *const u8,
    name_len: usize,
    buf: *const u8,
    len: usize,
    off: u64,
) -> i64 {
    let mut i = 0;
    while i < DEV_COUNT {
        if name_eq(&DEVS[i], name, name_len) {
            return match DEVS[i].write {
                Some(f) => f(buf, len, off),
                None => -1,
            };
        }
        i += 1;
    }
    -2
}

#[no_mangle]
pub unsafe extern "C" fn devfs_count() -> u32 {
    DEV_COUNT as u32
}

/// Writes a formatted "major name" table into `out`; returns bytes written.
#[no_mangle]
pub unsafe extern "C" fn devfs_list(out: *mut u8, cap: usize) -> usize {
    let mut pos = 0usize;
    let mut i = 0;
    while i < DEV_COUNT && pos + 2 < cap {
        let e = &DEVS[i];
        let mut num = [0u8; 8];
        let mut n = 0usize;
        let mut v = e.major;
        if v == 0 {
            num[n] = b'0';
            n += 1;
        } else {
            while v > 0 && n < 8 {
                num[n] = b'0' + (v % 10) as u8;
                n += 1;
                v /= 10;
            }
        }
        while n > 0 && pos + 1 < cap {
            n -= 1;
            *out.add(pos) = num[n];
            pos += 1;
        }
        if pos + 1 < cap {
            *out.add(pos) = b' ';
            pos += 1;
        }
        let mut k = 0;
        while k < 16 && e.name[k] != 0 && pos + 1 < cap {
            *out.add(pos) = e.name[k];
            pos += 1;
            k += 1;
        }
        if pos + 1 < cap {
            *out.add(pos) = b'\n';
            pos += 1;
        }
        i += 1;
    }
    if pos < cap {
        *out.add(pos) = 0;
    }
    pos
}
