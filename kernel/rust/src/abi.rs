// kernel/rust/src/abi.rs: shared C ABI structures and port I/O helpers.
use core::ffi::c_void;

#[repr(C)]
pub struct BootInfo {
    pub memory_map_entries: u64,
    pub usable_memory: u64,
    pub total_memory: u64,
    pub hhdm_offset: u64,
    pub kernel_phys: u64,
    pub kernel_virt: u64,
    pub fb_width: u32,
    pub fb_height: u32,
    pub fb_pitch: u32,
    pub fb_bpp: u32,
    pub fb_addr: *mut c_void,
}

#[inline(always)]
pub unsafe fn outb(port: u16, val: u8) {
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!(
        "out dx, al",
        in("al") val,
        in("dx") port,
        options(nomem, nostack, preserves_flags)
    );
    #[cfg(not(target_arch = "x86_64"))]
    let _ = (port, val);
}

#[inline(always)]
pub unsafe fn inb(port: u16) -> u8 {
    #[cfg(target_arch = "x86_64")]
    {
        let ret: u8;
        core::arch::asm!(
            "in al, dx",
            in("dx") port,
            out("al") ret,
            options(nomem, nostack, preserves_flags)
        );
        return ret;
    }
    #[cfg(not(target_arch = "x86_64"))]
    {
        let _ = port;
        0
    }
}

#[inline(always)]
pub unsafe fn outw(port: u16, val: u16) {
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!(
        "out dx, ax",
        in("ax") val,
        in("dx") port,
        options(nomem, nostack, preserves_flags)
    );
    #[cfg(not(target_arch = "x86_64"))]
    let _ = (port, val);
}

#[inline(always)]
pub unsafe fn outl(port: u16, val: u32) {
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!(
        "out dx, eax",
        in("eax") val,
        in("dx") port,
        options(nomem, nostack, preserves_flags)
    );
    #[cfg(not(target_arch = "x86_64"))]
    let _ = (port, val);
}

#[inline(always)]
pub unsafe fn inl(port: u16) -> u32 {
    #[cfg(target_arch = "x86_64")]
    {
        let ret: u32;
        core::arch::asm!(
            "in eax, dx",
            in("dx") port,
            out("eax") ret,
            options(nomem, nostack, preserves_flags)
        );
        return ret;
    }
    #[cfg(not(target_arch = "x86_64"))]
    {
        let _ = port;
        0
    }
}
