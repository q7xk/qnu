#![no_std]
#![no_main]

extern crate alloc;

pub mod kalloc;

#[global_allocator]
static GLOBAL_ALLOC: kalloc::KernelAlloc = kalloc::KernelAlloc;

pub mod abi;
pub mod acpi;
pub mod acpi_pm;
pub mod ahci;
pub mod blk;
pub mod blk_cache;
pub mod capability;
pub mod cgroup;
pub mod debug;
pub mod devfs;
pub mod disk;
pub mod dma;
pub mod dmesg;
pub mod epoll;
pub mod eventfd;
pub mod ext2;
pub mod fat32;
pub mod futex;
pub mod gfx;
pub mod initramfs;
pub mod inotify;
pub mod ipc_msg;
pub mod ipc_sem;
pub mod isofs;
pub mod keyboard;
pub mod minixfs;
pub mod module;
pub mod mount;
pub mod mouse;
pub mod namespace;
pub mod net;
pub mod nfs;
pub mod nvme;
pub mod part;
pub mod pci;
pub mod pipe;
pub mod procfs;
pub mod ptrace;
pub mod qnufs;
pub mod ramdisk;
pub mod random;
pub mod raw_sock;
pub mod resource;
pub mod route;
pub mod rtc;
pub mod seccomp;
pub mod selftest;
pub mod serial;
pub mod shm;
pub mod signal;
pub mod smp;
pub mod swap;
pub mod timer;
pub mod timerfd;
pub mod tty;
pub mod uaccess;
pub mod usb;
pub mod usb_hid;
pub mod vfs;
pub mod virtio_blk;
pub mod watchdog;

use core::panic::PanicInfo;

extern "C" {
    fn log_write(s: *const u8);
}

#[no_mangle]
pub extern "C" fn rust_kernel_init() {
    let msg = b"[RUST] Safe kernel components initialized\n\0";
    unsafe {
        log_write(msg.as_ptr());
        crate::timer::timer_init();
    }
}

/* ---- memory/string primitives (replace kernel/core/string.c) ---- */

#[no_mangle]
pub unsafe extern "C" fn memset(dst: *mut u8, c: i32, n: usize) -> *mut u8 {
    let mut i = 0usize;
    let b = c as u8;
    while i < n {
        core::ptr::write_volatile(dst.add(i), b);
        i += 1;
    }
    dst
}

#[no_mangle]
pub unsafe extern "C" fn memcpy(dst: *mut u8, src: *const u8, n: usize) -> *mut u8 {
    let mut i = 0usize;
    while i < n {
        core::ptr::write_volatile(dst.add(i), core::ptr::read_volatile(src.add(i)));
        i += 1;
    }
    dst
}

#[no_mangle]
pub unsafe extern "C" fn memmove(dst: *mut u8, src: *const u8, n: usize) -> *mut u8 {
    if (dst as usize) < (src as usize) {
        let mut i = 0usize;
        while i < n { core::ptr::write_volatile(dst.add(i), core::ptr::read_volatile(src.add(i))); i += 1; }
    } else if (dst as usize) > (src as usize) {
        let mut i = n;
        while i > 0 { i -= 1; core::ptr::write_volatile(dst.add(i), core::ptr::read_volatile(src.add(i))); }
    }
    dst
}

#[no_mangle]
pub unsafe extern "C" fn memcmp(a: *const u8, b: *const u8, n: usize) -> i32 {
    let mut i = 0usize;
    while i < n {
        let x = core::ptr::read_volatile(a.add(i));
        let y = core::ptr::read_volatile(b.add(i));
        if x != y { return x as i32 - y as i32; }
        i += 1;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn strlen(s: *const u8) -> usize {
    let mut n = 0usize;
    while core::ptr::read_volatile(s.add(n)) != 0 { n += 1; }
    n
}

/* ---- extra Rust kernel service: CRC32 for VFS ---- */
#[no_mangle]
pub unsafe extern "C" fn rust_crc32(data: *const u8, len: u64) -> u32 {
    let mut crc: u32 = 0xFFFF_FFFF;
    let mut i: u64 = 0;
    while i < len {
        crc ^= core::ptr::read_volatile(data.add(i as usize)) as u32;
        let mut j = 0;
        while j < 8 {
            let mask = (crc & 1).wrapping_neg();
            crc = (crc >> 1) ^ (0xEDB88320u32 & mask);
            j += 1;
        }
        i += 1;
    }
    !crc
}

/* ---- HAL (replaces kernel/hal/hal.c) ---- */
#[no_mangle]
pub extern "C" fn hal_init() {}
#[no_mangle]
pub extern "C" fn hal_cpu_halt() {
    #[cfg(target_arch="x86_64")] unsafe { core::arch::asm!("hlt"); }
    #[cfg(target_arch="aarch64")] unsafe { core::arch::asm!("wfe"); }
    #[cfg(any(target_arch="riscv64", target_arch="riscv32"))] unsafe { core::arch::asm!("wfi"); }
}
#[no_mangle]
pub extern "C" fn hal_irq_enable() {
    #[cfg(target_arch="x86_64")] unsafe { core::arch::asm!("sti"); }
    #[cfg(target_arch="aarch64")] unsafe { core::arch::asm!("msr daifclr, #2"); }
    #[cfg(any(target_arch="riscv64", target_arch="riscv32"))] unsafe { core::arch::asm!("csrsi mstatus, 8"); }
}
#[no_mangle]
pub extern "C" fn hal_irq_disable() {
    #[cfg(target_arch="x86_64")] unsafe { core::arch::asm!("cli"); }
    #[cfg(target_arch="aarch64")] unsafe { core::arch::asm!("msr daifset, #2"); }
    #[cfg(any(target_arch="riscv64", target_arch="riscv32"))] unsafe { core::arch::asm!("csrci mstatus, 8"); }
}
#[no_mangle]
pub extern "C" fn hal_timer_ticks() -> u64 { unsafe { pit_get_ticks() } }

/* ---- PIT (replaces kernel/drivers/pit.c) ---- */
static mut PIT_TICKS: u64 = 0;
#[no_mangle]
pub extern "C" fn pit_tick() {
    unsafe {
        PIT_TICKS = PIT_TICKS.wrapping_add(1);
        crate::timer::timer_tick();
    }
}
#[no_mangle]
pub extern "C" fn pit_get_ticks() -> u64 { unsafe { core::ptr::read_volatile(&PIT_TICKS) } }
#[no_mangle]
pub extern "C" fn pit_init(hz_in: u32) {
    let mut hz = hz_in; if hz == 0 { hz = 100; }
    let mut divisor = 1193182u32 / hz; if divisor == 0 { divisor = 1; } if divisor > 0xFFFF { divisor = 0xFFFF; }
    #[cfg(target_arch="x86_64")]
    unsafe {
        core::arch::asm!("out dx, al", in("dx") 0x43u16, in("al") 0x36u8, options(nomem, nostack, preserves_flags));
        core::arch::asm!("out dx, al", in("dx") 0x40u16, in("al") (divisor & 0xFF) as u8, options(nomem, nostack, preserves_flags));
        core::arch::asm!("out dx, al", in("dx") 0x40u16, in("al") ((divisor >> 8) & 0xFF) as u8, options(nomem, nostack, preserves_flags));
    }
    #[cfg(not(target_arch="x86_64"))]
    let _ = divisor;
}

#[no_mangle]
pub unsafe extern "C" fn panic(msg: *const u8) -> ! {
    log_write(b"\n[KERNEL PANIC] \0".as_ptr());
    if !msg.is_null() { log_write(msg); } else { log_write(b"(unknown)\0".as_ptr()); }
    log_write(b"\n\0".as_ptr());
    #[cfg(target_arch = "x86_64")]
    crate::debug::qnu_stack_trace(8);
    loop {
        #[cfg(target_arch="x86_64")] core::arch::asm!("cli; hlt");
        #[cfg(target_arch="aarch64")] core::arch::asm!("msr daifset, #2; wfe");
        #[cfg(any(target_arch="riscv64", target_arch="riscv32"))] core::arch::asm!("csrci mstatus, 8; wfi");
        #[cfg(not(any(target_arch="x86_64",target_arch="aarch64",target_arch="riscv64",target_arch="riscv32")))] core::hint::spin_loop();
    }
}

#[no_mangle]
pub unsafe extern "C" fn qnu_assert(cond: bool, expr: *const u8, file: *const u8, line: i32) {
    if cond { return; }
    log_write(b"\n[ASSERT FAILED] \0".as_ptr());
    if !expr.is_null() { log_write(expr); }
    log_write(b" at \0".as_ptr());
    if !file.is_null() { log_write(file); }
    log_write(b"\n\0".as_ptr());
    panic(b"assertion failed\0".as_ptr());
}

struct PanicWriter {
    buf: [u8; 192],
    len: usize,
}

impl PanicWriter {
    fn flush(&mut self) {
        if self.len > 0 {
            self.buf[self.len] = 0;
            unsafe { log_write(self.buf.as_ptr()); }
            self.len = 0;
        }
    }
}

impl core::fmt::Write for PanicWriter {
    fn write_str(&mut self, s: &str) -> core::fmt::Result {
        for &b in s.as_bytes() {
            if b == b'\n' {
                self.flush();
                unsafe { log_write(b"\n\0".as_ptr()); }
                continue;
            }
            if self.len >= self.buf.len() - 1 {
                self.flush();
            }
            self.buf[self.len] = b;
            self.len += 1;
        }
        Ok(())
    }
}

#[panic_handler]
fn rust_panic_handler(info: &PanicInfo) -> ! {
    use core::fmt::Write;
    #[cfg(target_arch = "x86_64")]
    unsafe { core::arch::asm!("cli", options(nomem, nostack)); }
    unsafe { log_write(b"\n[RUST PANIC] \0".as_ptr()); }
    let mut w = PanicWriter { buf: [0; 192], len: 0 };
    let _ = write!(&mut w, "{}", info);
    w.flush();
    unsafe {
        log_write(b"\n\0".as_ptr());
        #[cfg(target_arch = "x86_64")]
        crate::debug::qnu_stack_trace(16);
    }
    loop {
        #[cfg(target_arch="x86_64")] unsafe { core::arch::asm!("cli; hlt"); }
        #[cfg(target_arch="aarch64")] unsafe { core::arch::asm!("msr daifset, #2; wfe"); }
        #[cfg(any(target_arch="riscv64", target_arch="riscv32"))] unsafe { core::arch::asm!("csrci mstatus, 8; wfi"); }
        #[cfg(not(any(target_arch="x86_64",target_arch="aarch64",target_arch="riscv64",target_arch="riscv32")))] core::hint::spin_loop();
    }
}
