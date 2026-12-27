// kernel/rust/src/procfs.rs: /proc virtual filesystem entries (append_str, append_u64, write_proc_file).
use crate::vfs::{vfs_create, vfs_lookup, vfs_write, VFS_DEV, VFS_DIR, VFS_FILE};

extern "C" {
    fn pit_get_ticks() -> u64;
    fn smp_cpu_count() -> u32;
    fn smp_online_cpus() -> u32;
    fn pmm_free_pages() -> u64;
    fn heap_stats(total: *mut u64, used: *mut u64);
    fn log_ok(msg: *const u8);
}

unsafe fn append_str(dst: *mut u8, mut pos: usize, cap: usize, s: *const u8) -> usize {
    let mut i: usize = 0;
    while *s.add(i) != 0 && pos + 1 < cap {
        *dst.add(pos) = *s.add(i);
        pos += 1;
        i += 1;
    }
    *dst.add(pos) = 0;
    pos
}

unsafe fn append_u64(dst: *mut u8, mut pos: usize, cap: usize, val: u64) -> usize {
    let mut tmp = [0u8; 24];
    let mut n: usize = 0;
    let mut v = val;
    if v == 0 {
        tmp[n] = b'0';
        n += 1;
    } else {
        while v > 0 && n < tmp.len() {
            tmp[n] = b'0' + (v % 10) as u8;
            n += 1;
            v /= 10;
        }
    }
    while n > 0 && pos + 1 < cap {
        n -= 1;
        *dst.add(pos) = tmp[n];
        pos += 1;
    }
    *dst.add(pos) = 0;
    pos
}

unsafe fn write_proc_file(path: *const u8, content: *const u8, len: usize) {
    let mut n = vfs_lookup(path);
    if n.is_null() {
        n = vfs_create(path, VFS_FILE);
    }
    if !n.is_null() {
        vfs_write(n, 0, content as *const core::ffi::c_void, len as u64);
    }
}

#[no_mangle]
pub unsafe extern "C" fn procfs_refresh() {
    let mut buf = [0u8; 256];
    let mut pos: usize = 0;

    pos = append_str(
        buf.as_mut_ptr(),
        pos,
        buf.len(),
        b"QNU version 0.1 (x86_64) freestanding\n\0".as_ptr(),
    );
    write_proc_file(b"/proc/version\0".as_ptr(), buf.as_ptr(), pos);

    pos = 0;
    pos = append_str(
        buf.as_mut_ptr(),
        pos,
        buf.len(),
        b"arch: x86_64\ncpus_total: \0".as_ptr(),
    );
    pos = append_u64(buf.as_mut_ptr(), pos, buf.len(), smp_cpu_count() as u64);
    pos = append_str(
        buf.as_mut_ptr(),
        pos,
        buf.len(),
        b"\ncpus_online: \0".as_ptr(),
    );
    pos = append_u64(buf.as_mut_ptr(), pos, buf.len(), smp_online_cpus() as u64);
    pos = append_str(buf.as_mut_ptr(), pos, buf.len(), b"\n\0".as_ptr());
    write_proc_file(b"/proc/cpuinfo\0".as_ptr(), buf.as_ptr(), pos);

    let free_kb = pmm_free_pages() * 4;
    let mut heap_total: u64 = 0;
    let mut heap_used: u64 = 0;
    heap_stats(&mut heap_total, &mut heap_used);
    pos = 0;
    pos = append_str(buf.as_mut_ptr(), pos, buf.len(), b"MemFree: \0".as_ptr());
    pos = append_u64(buf.as_mut_ptr(), pos, buf.len(), free_kb);
    pos = append_str(
        buf.as_mut_ptr(),
        pos,
        buf.len(),
        b" kB\nHeapTotal: \0".as_ptr(),
    );
    pos = append_u64(buf.as_mut_ptr(), pos, buf.len(), heap_total);
    pos = append_str(
        buf.as_mut_ptr(),
        pos,
        buf.len(),
        b" B\nHeapUsed: \0".as_ptr(),
    );
    pos = append_u64(buf.as_mut_ptr(), pos, buf.len(), heap_used);
    pos = append_str(buf.as_mut_ptr(), pos, buf.len(), b" B\n\0".as_ptr());
    write_proc_file(b"/proc/meminfo\0".as_ptr(), buf.as_ptr(), pos);

    let ticks = pit_get_ticks();
    pos = 0;
    pos = append_u64(buf.as_mut_ptr(), pos, buf.len(), ticks / 100);
    pos = append_str(buf.as_mut_ptr(), pos, buf.len(), b".\0".as_ptr());
    let cs = ticks % 100;
    if cs < 10 {
        pos = append_str(buf.as_mut_ptr(), pos, buf.len(), b"0\0".as_ptr());
    }
    pos = append_u64(buf.as_mut_ptr(), pos, buf.len(), cs);
    pos = append_str(buf.as_mut_ptr(), pos, buf.len(), b" s\n\0".as_ptr());
    write_proc_file(b"/proc/uptime\0".as_ptr(), buf.as_ptr(), pos);
}

#[no_mangle]
pub unsafe extern "C" fn procfs_init() {
    let mut proc_dir = vfs_lookup(b"/proc\0".as_ptr());
    if proc_dir.is_null() {
        proc_dir = vfs_create(b"/proc\0".as_ptr(), VFS_DIR);
    }
    if !proc_dir.is_null() {
        (*proc_dir).flags |= VFS_DEV;
    }
    procfs_refresh();
    log_ok(b"Dynamic procfs initialized\0".as_ptr());
}
