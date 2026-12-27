// kernel/rust/src/debug.rs: panic backtrace and kernel diagnostics.
use crate::abi::BootInfo;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
    fn boot_info_get() -> *const BootInfo;
    fn pmm_free_pages() -> u64;
    fn smp_online_cpus() -> u32;
    fn timer_uptime_sec() -> u64;
}

/// Walks the x86_64 frame-pointer chain and prints return addresses.
#[no_mangle]
pub unsafe extern "C" fn qnu_stack_trace(max_frames: u32) {
    #[cfg(target_arch = "x86_64")]
    {
        let mut rbp: u64;
        core::arch::asm!("mov {}, rbp", out(reg) rbp, options(nomem, nostack, preserves_flags));
        let mut frame = 0u32;
        while frame < max_frames && frame < 16 {
            if rbp == 0 || rbp < 0xFFFF_8000_0000_0000 || (rbp & 7) != 0 {
                break;
            }
            let saved_rbp = core::ptr::read_volatile(rbp as *const u64);
            let ret = core::ptr::read_volatile((rbp + 8) as *const u64);
            if ret == 0 {
                break;
            }
            log_printf(
                b"[TRACE] #%u rip=0x%lx rbp=0x%lx\n\0".as_ptr(),
                frame,
                ret,
                rbp,
            );
            if saved_rbp <= rbp || (saved_rbp & 7) != 0 {
                break;
            }
            rbp = saved_rbp;
            frame += 1;
        }
    }
    #[cfg(not(target_arch = "x86_64"))]
    let _ = max_frames;
}

#[no_mangle]
pub unsafe extern "C" fn qnu_kernel_info() {
    let bi = boot_info_get();
    let total_kb = if bi.is_null() {
        0
    } else {
        (*bi).total_memory / 1024
    };
    let free_kb = pmm_free_pages() * 4;
    log_printf(
        b"[QNU] 0.2-christmas x86_64 uptime=%lus cpus=%u mem=%lukB free=%lukB\n\0".as_ptr(),
        timer_uptime_sec(),
        smp_online_cpus() as u32,
        total_kb,
        free_kb,
    );
}
