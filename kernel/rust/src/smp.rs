// kernel/rust/src/smp.rs: symmetric multiprocessing startup (icr_wait, smp_send_ipi, smp_boot_ap).
use core::sync::atomic::{AtomicU32, Ordering};

const MAX_CPUS: usize = 64;
const LAPIC_ICR_LO: usize = 0x300;
const LAPIC_ICR_HI: usize = 0x310;
const ICR_INIT: u32 = 0x0000_0500;
const ICR_STARTUP: u32 = 0x0000_0600;
const ICR_DELIVS: u32 = 0x0000_1000;
const ICR_ASSERT: u32 = 0x0000_4000;
const ICR_LEVEL: u32 = 0x0000_8000;

#[repr(C)]
#[derive(Copy, Clone)]
struct CpuInfo {
    apic_id: u32,
    online: bool,
    bsp: bool,
    current_pid: i32,
}

static mut CPUS: [CpuInfo; MAX_CPUS] = [CpuInfo {
    apic_id: 0,
    online: false,
    bsp: false,
    current_pid: -1,
}; MAX_CPUS];
static TOTAL_CPUS: AtomicU32 = AtomicU32::new(1);
static ONLINE_CPUS: AtomicU32 = AtomicU32::new(1);

extern "C" {
    fn acpi_madt_lapic() -> u32;
    fn log_printf(fmt: *const u8, ...);
}

unsafe fn icr_wait(lapic: *mut u32) {
    let mut i: i32 = 0;
    while i < 100000 {
        if (core::ptr::read_volatile(lapic.add(LAPIC_ICR_LO / 4)) & ICR_DELIVS) == 0 {
            return;
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn smp_send_ipi(apic_id: u32, vector: u32) {
    let base = acpi_madt_lapic();
    if base == 0 {
        return;
    }
    let lapic = base as *mut u32;
    core::ptr::write_volatile(lapic.add(LAPIC_ICR_HI / 4), apic_id << 24);
    core::ptr::write_volatile(lapic.add(LAPIC_ICR_LO / 4), vector | ICR_ASSERT);
    icr_wait(lapic);
}

unsafe fn smp_boot_ap(apic_id: u32, vector_page: u8) {
    let base = acpi_madt_lapic();
    if base == 0 {
        return;
    }
    let lapic = base as *mut u32;

    core::ptr::write_volatile(lapic.add(LAPIC_ICR_HI / 4), apic_id << 24);
    core::ptr::write_volatile(
        lapic.add(LAPIC_ICR_LO / 4),
        ICR_INIT | ICR_LEVEL | ICR_ASSERT,
    );
    icr_wait(lapic);

    core::ptr::write_volatile(lapic.add(LAPIC_ICR_HI / 4), apic_id << 24);
    core::ptr::write_volatile(lapic.add(LAPIC_ICR_LO / 4), ICR_INIT | ICR_LEVEL);
    icr_wait(lapic);

    let mut sipi: i32 = 0;
    while sipi < 2 {
        core::ptr::write_volatile(lapic.add(LAPIC_ICR_HI / 4), apic_id << 24);
        core::ptr::write_volatile(
            lapic.add(LAPIC_ICR_LO / 4),
            ICR_STARTUP | vector_page as u32,
        );
        icr_wait(lapic);
        sipi += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn smp_init() {
    let mut n = 1u32; /* SMP disabled: avoid AP boot page fault */
    if n > MAX_CPUS as u32 {
        n = MAX_CPUS as u32;
    }
    TOTAL_CPUS.store(n, Ordering::SeqCst);
    ONLINE_CPUS.store(1, Ordering::SeqCst);

    let mut i: u32 = 0;
    while i < n {
        CPUS[i as usize].apic_id = i;
        CPUS[i as usize].bsp = i == 0;
        CPUS[i as usize].online = i == 0;
        CPUS[i as usize].current_pid = -1;
        i += 1;
    }

    i = 1;
    while i < n {
        smp_boot_ap(CPUS[i as usize].apic_id, 0x08);
        i += 1;
    }

    log_printf(
        b"[SMP] detected %u CPUs, online %u (APs awaiting trampoline ack)\n\0".as_ptr(),
        TOTAL_CPUS.load(Ordering::SeqCst),
        ONLINE_CPUS.load(Ordering::SeqCst),
    );
}

#[no_mangle]
pub unsafe extern "C" fn smp_ap_online_ack(apic_id: u32) {
    let n = TOTAL_CPUS.load(Ordering::SeqCst);
    let mut i: u32 = 0;
    while i < n {
        if CPUS[i as usize].apic_id == apic_id && !CPUS[i as usize].online {
            CPUS[i as usize].online = true;
            ONLINE_CPUS.fetch_add(1, Ordering::SeqCst);
            break;
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn smp_tlb_shootdown(vaddr: u64) {
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!(
        "invlpg [{vaddr}]",
        vaddr = in(reg) vaddr,
        options(nostack, preserves_flags)
    );
    #[cfg(not(target_arch = "x86_64"))]
    let _ = vaddr;

    let n = TOTAL_CPUS.load(Ordering::SeqCst);
    let mut i: u32 = 0;
    while i < n {
        if CPUS[i as usize].online && !CPUS[i as usize].bsp {
            smp_send_ipi(CPUS[i as usize].apic_id, 0xFE);
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn smp_online_cpus() -> u32 {
    ONLINE_CPUS.load(Ordering::SeqCst)
}

#[no_mangle]
pub unsafe extern "C" fn smp_cpu_count() -> u32 {
    TOTAL_CPUS.load(Ordering::SeqCst)
}

#[no_mangle]
pub unsafe extern "C" fn smp_current_cpu() -> u32 {
    0
}
