// kernel/rust/src/procfs.rs: dynamic /proc virtual filesystem entries.
use crate::abi::BootInfo;
use crate::blk::{blk_at, blk_count, BlkDev};
use crate::devfs::devfs_list;
use crate::rtc::rtc_unix_epoch;
use crate::timer::{timer_active_count, timer_heartbeats, timer_ticks, timer_uptime_ms, timer_uptime_sec};
use crate::vfs::{vfs_create, vfs_lookup, vfs_write, VFS_DEV, VFS_DIR, VFS_FILE};

extern "C" {
    fn smp_cpu_count() -> u32;
    fn smp_online_cpus() -> u32;
    fn pmm_free_pages() -> u64;
    fn heap_stats(total: *mut u64, used: *mut u64);
    fn boot_info_get() -> *const BootInfo;
    fn log_ok(msg: *const u8);
}

struct Buf {
    data: [u8; 1024],
    pos: usize,
}

impl Buf {
    fn new() -> Self {
        Buf {
            data: [0; 1024],
            pos: 0,
        }
    }
    fn push(&mut self, b: u8) {
        if self.pos + 2 < self.data.len() {
            self.data[self.pos] = b;
            self.pos += 1;
            self.data[self.pos] = 0;
        }
    }
    fn s(&mut self, s: &[u8]) {
        let mut i = 0;
        while i < s.len() && s[i] != 0 {
            self.push(s[i]);
            i += 1;
        }
    }
    fn u(&mut self, v: u64) {
        let mut tmp = [0u8; 24];
        let mut n = 0usize;
        let mut x = v;
        if x == 0 {
            tmp[n] = b'0';
            n += 1;
        } else {
            while x > 0 && n < tmp.len() {
                tmp[n] = b'0' + (x % 10) as u8;
                n += 1;
                x /= 10;
            }
        }
        while n > 0 {
            n -= 1;
            self.push(tmp[n]);
        }
    }
    fn kb(&mut self, bytes: u64) {
        self.u(bytes / 1024);
        self.s(b" kB\n");
    }
}

unsafe fn write_proc_file(path: *const u8, buf: &Buf) {
    let mut n = vfs_lookup(path);
    if n.is_null() {
        n = vfs_create(path, VFS_FILE);
    }
    if !n.is_null() {
        vfs_write(
            n,
            0,
            buf.data.as_ptr() as *const core::ffi::c_void,
            (buf.pos + 1) as u64,
        );
    }
}

unsafe fn mkdir_proc(path: *const u8) {
    let mut n = vfs_lookup(path);
    if n.is_null() {
        n = vfs_create(path, VFS_DIR);
    }
    if !n.is_null() {
        (*n).flags |= VFS_DEV;
    }
}

#[no_mangle]
pub unsafe extern "C" fn procfs_refresh() {
    let mut b = Buf::new();
    let ticks = timer_ticks();
    let up_ms = timer_uptime_ms();
    let up_sec = timer_uptime_sec();
    let free_pages = pmm_free_pages();
    let mut heap_total: u64 = 0;
    let mut heap_used: u64 = 0;
    heap_stats(&mut heap_total, &mut heap_used);
    let bi = boot_info_get();
    let total_mem = if bi.is_null() { 0 } else { (*bi).total_memory };
    let free_mem = free_pages * 4096;

    /* /proc/version */
    b.s(b"QNU version 0.2-christmas (x86_64) #1 QNU PREEMPT\n");
    write_proc_file(b"/proc/version\0".as_ptr(), &b);

    /* /proc/sys/kernel/{ostype,osrelease,hostname} */
    b = Buf::new();
    b.s(b"QNU\n");
    write_proc_file(b"/proc/sys/kernel/ostype\0".as_ptr(), &b);
    b = Buf::new();
    b.s(b"0.2-christmas\n");
    write_proc_file(b"/proc/sys/kernel/osrelease\0".as_ptr(), &b);
    b = Buf::new();
    b.s(b"qnu\n");
    write_proc_file(b"/proc/sys/kernel/hostname\0".as_ptr(), &b);

    /* /proc/cpuinfo */
    b = Buf::new();
    b.s(b"arch: x86_64\ncpus_total: ");
    b.u(smp_cpu_count() as u64);
    b.s(b"\ncpus_online: ");
    b.u(smp_online_cpus() as u64);
    b.s(b"\nheartbeats: ");
    b.u(timer_heartbeats());
    b.s(b"\n");
    write_proc_file(b"/proc/cpuinfo\0".as_ptr(), &b);

    /* /proc/meminfo */
    b = Buf::new();
    b.s(b"MemTotal: ");
    b.kb(total_mem);
    b.s(b"MemFree: ");
    b.kb(free_mem);
    b.s(b"MemAvailable: ");
    b.kb(free_mem);
    b.s(b"Buffers: 0 kB\nCached: 0 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB\nHeapTotal: ");
    b.u(heap_total);
    b.s(b" B\nHeapUsed: ");
    b.u(heap_used);
    b.s(b" B\n");
    write_proc_file(b"/proc/meminfo\0".as_ptr(), &b);

    /* /proc/uptime: uptime idle idle (live) */
    b = Buf::new();
    b.u(up_sec);
    b.push(b'.');
    let cs = (up_ms % 1000) / 10;
    if cs < 10 {
        b.push(b'0');
    }
    b.u(cs);
    b.s(b" ");
    b.u(up_sec);
    b.s(b".00 ");
    b.u(up_sec);
    b.s(b".00\n");
    write_proc_file(b"/proc/uptime\0".as_ptr(), &b);

    /* /proc/stat */
    b = Buf::new();
    b.s(b"cpu  ");
    b.u(ticks.saturating_sub(timer_heartbeats()));
    b.s(b" 0 0 ");
    b.u(timer_heartbeats());
    b.s(b"\nintr ");
    b.u(ticks);
    b.s(b"\nctxt 0\nbtime ");
    b.u(rtc_unix_epoch() as u64);
    b.s(b"\nprocesses 1\nprocs_running 1\nprocs_blocked 0\n");
    write_proc_file(b"/proc/stat\0".as_ptr(), &b);

    /* /proc/loadavg (run-queue sampling not implemented: 1 runnable task) */
    b = Buf::new();
    b.s(b"0.00 0.00 0.00 1/1 -\n");
    write_proc_file(b"/proc/loadavg\0".as_ptr(), &b);

    /* /proc/devices */
    b = Buf::new();
    b.s(b"Character devices:\n");
    let mut dev_buf = [0u8; 512];
    let n = devfs_list(dev_buf.as_mut_ptr(), dev_buf.len());
    let mut i = 0;
    while i < n && dev_buf[i] != 0 {
        b.push(dev_buf[i]);
        i += 1;
    }
    write_proc_file(b"/proc/devices\0".as_ptr(), &b);

    /* /proc/mounts */
    b = Buf::new();
    b.s(b"ramfs / ramfs rw 0 0\nproc /proc proc ro 0 0\ndevtmpfs /dev devtmpfs rw 0 0\n");
    write_proc_file(b"/proc/mounts\0".as_ptr(), &b);

    /* /proc/partitions */
    b = Buf::new();
    b.s(b"major minor  #blocks  name\n");
    let mut idx = 0;
    while idx < blk_count() {
        let d: *mut BlkDev = blk_at(idx);
        if !d.is_null() {
            b.s(b"   0     ");
            b.u(idx as u64);
            b.s(b"  ");
            b.u((*d).sectors / 2);
            b.s(b"  ");
            let mut k = 0;
            while k < 16 && (*d).name[k] != 0 {
                b.push((*d).name[k]);
                k += 1;
            }
            b.push(b'\n');
        }
        idx += 1;
    }
    write_proc_file(b"/proc/partitions\0".as_ptr(), &b);

    /* /proc/timer_list */
    b = Buf::new();
    b.s(b"tick_rate: 100 Hz\ntick_ms: 10\nticks: ");
    b.u(ticks);
    b.s(b"\nuptime_ms: ");
    b.u(up_ms);
    b.s(b"\nactive_timers: ");
    b.u(timer_active_count() as u64);
    b.s(b"\nheartbeats: ");
    b.u(timer_heartbeats());
    b.s(b"\n");
    write_proc_file(b"/proc/timer_list\0".as_ptr(), &b);

    /* /proc/interrupts */
    b = Buf::new();
    b.s(b"           CPU0\n  0: ");
    b.u(ticks);
    b.s(b"  IO-APIC  timer (PIT)\n  1: 0  IO-APIC  keyboard\n");
    write_proc_file(b"/proc/interrupts\0".as_ptr(), &b);
}

#[no_mangle]
pub unsafe extern "C" fn procfs_init() {
    mkdir_proc(b"/proc\0".as_ptr());
    mkdir_proc(b"/proc/sys\0".as_ptr());
    mkdir_proc(b"/proc/sys/kernel\0".as_ptr());
    crate::devfs::devfs_init();
    crate::debug::qnu_kernel_info();
    procfs_refresh();
    let _ = crate::selftest::selftest_run_all();
    log_ok(b"Dynamic procfs initialized\0".as_ptr());
}
