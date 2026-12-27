// kernel/rust/src/acpi_pm.rs: ACPI power management actions (acpi_pm_init, acpi_sleep, acpi_shutdown).
use crate::abi::{outb, outw};
use core::ffi::c_void;
use core::ptr::{addr_of, read_unaligned};

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct AcpiGas {
    address_space: u8,
    bit_width: u8,
    bit_offset: u8,
    access_size: u8,
    address: u64,
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct AcpiFadt {
    signature: [u8; 4],
    length: u32,
    revision: u8,
    checksum: u8,
    oemid: [u8; 6],
    oem_table_id: [u8; 8],
    oem_revision: u32,
    creator_id: u32,
    creator_revision: u32,
    firmware_ctrl: u32,
    dsdt: u32,
    reserved: u8,
    preferred_pm_profile: u8,
    sci_interrupt: u16,
    smi_command_port: u32,
    acpi_enable: u8,
    acpi_disable: u8,
    s4bios_req: u8,
    pstate_control: u8,
    pm1a_event_block: u32,
    pm1b_event_block: u32,
    pm1a_control_block: u32,
    pm1b_control_block: u32,
    pm2_control_block: u32,
    pm_timer_block: u32,
    gpe0_block: u32,
    gpe1_block: u32,
    pm1_event_length: u8,
    pm1_control_length: u8,
    pm2_control_length: u8,
    pm_timer_length: u8,
    gpe0_length: u8,
    gpe1_length: u8,
    gpe1_base: u8,
    cstate_control: u8,
    worst_c2_latency: u16,
    worst_c3_latency: u16,
    flush_size: u16,
    flush_stride: u16,
    duty_offset: u8,
    duty_width: u8,
    day_alarm: u8,
    month_alarm: u8,
    century: u8,
    boot_arch_flags: u16,
    reserved2: u8,
    flags: u32,
    reset_reg: AcpiGas,
    reset_value: u8,
}

static mut FADT: *mut AcpiFadt = core::ptr::null_mut();
static mut PM1A_CNT: u16 = 0;
static mut PM1B_CNT: u16 = 0;
const SLP_TYPA: u16 = 5;
const SLP_TYPB: u16 = 5;

extern "C" {
    fn acpi_find_sdt(sig: *const u8) -> *mut c_void;
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

#[no_mangle]
pub unsafe extern "C" fn acpi_pm_init() {
    FADT = acpi_find_sdt(b"FACP\0".as_ptr()) as *mut AcpiFadt;
    if FADT.is_null() {
        log_write(b"[ACPI-PM] FADT not found\n\0".as_ptr());
        return;
    }
    PM1A_CNT = read_unaligned(addr_of!((*FADT).pm1a_control_block)) as u16;
    PM1B_CNT = read_unaligned(addr_of!((*FADT).pm1b_control_block)) as u16;
    let smi_port = read_unaligned(addr_of!((*FADT).smi_command_port));
    let acpi_enable = read_unaligned(addr_of!((*FADT).acpi_enable));
    if smi_port != 0 && acpi_enable != 0 {
        outb(smi_port as u16, acpi_enable);
    }
    log_printf(
        b"[ACPI-PM] FADT initialized pm1a=0x%x pm1b=0x%x\n\0".as_ptr(),
        PM1A_CNT as u32,
        PM1B_CNT as u32,
    );
}

#[no_mangle]
pub unsafe extern "C" fn acpi_sleep(state: u8) {
    if PM1A_CNT == 0 {
        return;
    }
    let val_a = (((state & 7) as u16) << 10) | (1 << 13);
    outw(PM1A_CNT, val_a);
    if PM1B_CNT != 0 {
        let val_b = (((state & 7) as u16) << 10) | (1 << 13);
        outw(PM1B_CNT, val_b);
    }
}

#[no_mangle]
pub unsafe extern "C" fn acpi_shutdown() {
    log_write(b"[ACPI-PM] powering off (S5)\n\0".as_ptr());
    if PM1A_CNT != 0 {
        outw(PM1A_CNT, (SLP_TYPA << 10) | (1 << 13));
    }
    if PM1B_CNT != 0 {
        outw(PM1B_CNT, (SLP_TYPB << 10) | (1 << 13));
    }
    /* QEMU / Bochs fallback */
    outw(0x604, 0x2000);
    outw(0xB004, 0x2000);
    loop {
        #[cfg(target_arch = "x86_64")]
        core::arch::asm!("cli", "hlt", options(nomem, nostack, preserves_flags));
        #[cfg(not(target_arch = "x86_64"))]
        core::hint::spin_loop();
    }
}

#[no_mangle]
pub unsafe extern "C" fn acpi_reboot() {
    log_write(b"[ACPI-PM] rebooting system\n\0".as_ptr());
    if !FADT.is_null() {
        let addr_space = read_unaligned(addr_of!((*FADT).reset_reg.address_space));
        let address = read_unaligned(addr_of!((*FADT).reset_reg.address));
        let reset_value = read_unaligned(addr_of!((*FADT).reset_value));
        if addr_space == 1 && address != 0 {
            outb(address as u16, reset_value);
        }
    }
    /* 8042 keyboard controller reset fallback */
    outb(0x64, 0xFE);
    loop {
        #[cfg(target_arch = "x86_64")]
        core::arch::asm!("cli", "hlt", options(nomem, nostack, preserves_flags));
        #[cfg(not(target_arch = "x86_64"))]
        core::hint::spin_loop();
    }
}
