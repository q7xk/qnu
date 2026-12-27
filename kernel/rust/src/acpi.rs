// kernel/rust/src/acpi.rs: ACPI table discovery and parsing (checksum_ok, parse_madt, acpi_init).
use crate::abi::BootInfo;
use core::ffi::c_void;
use core::ptr::{addr_of, read_unaligned};

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct Rsdp {
    signature: [u8; 8],
    checksum: u8,
    oemid: [u8; 6],
    revision: u8,
    rsdt_address: u32,
    length: u32,
    xsdt_address: u64,
    ext_checksum: u8,
    reserved: [u8; 3],
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct SdtHeader {
    signature: [u8; 4],
    length: u32,
    revision: u8,
    checksum: u8,
    oemid: [u8; 6],
    oem_table_id: [u8; 8],
    oem_revision: u32,
    creator_id: u32,
    creator_revision: u32,
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct Madt {
    hdr: SdtHeader,
    lapic_addr: u32,
    flags: u32,
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct MadtEntry {
    entry_type: u8,
    length: u8,
}

static mut XSDT: *mut SdtHeader = core::ptr::null_mut();
static mut SDT_COUNT: u32 = 0;
static mut HHDM: u64 = 0;
static mut MADT_LAPIC_ADDR: u32 = 0;
static mut MADT_IOAPIC_ADDR: u32 = 0;
static mut MADT_CPU_COUNT: u32 = 0;
static mut MADT_FOUND: bool = false;

extern "C" {
    fn boot_info_get() -> *const BootInfo;
    fn boot_rsdp() -> *mut c_void;
    fn vmm_map(virt: u64, phys: u64, flags: u64);
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

unsafe fn checksum_ok(ptr: *const c_void, len: usize) -> bool {
    let p = ptr as *const u8;
    let mut sum: u8 = 0;
    let mut i: usize = 0;
    while i < len {
        sum = sum.wrapping_add(*p.add(i));
        i += 1;
    }
    sum == 0
}

unsafe fn entry_size() -> u32 {
    if read_unaligned(addr_of!((*XSDT).signature))[0] == b'X' {
        8
    } else {
        4
    }
}

unsafe fn entry_addr(i: u32, esz: u32) -> u64 {
    let base = (XSDT as *const u8).add(core::mem::size_of::<SdtHeader>());
    if esz == 8 {
        read_unaligned(base.add((i * 8) as usize) as *const u64)
    } else {
        read_unaligned(base.add((i * 4) as usize) as *const u32) as u64
    }
}

unsafe fn parse_madt(m: *const Madt) {
    MADT_FOUND = true;
    MADT_LAPIC_ADDR = read_unaligned(addr_of!((*m).lapic_addr));
    MADT_CPU_COUNT = 0;
    MADT_IOAPIC_ADDR = 0;

    let mut p = (m as *const u8).add(core::mem::size_of::<Madt>());
    let end = (m as *const u8).add(read_unaligned(addr_of!((*m).hdr.length)) as usize);
    while p.add(core::mem::size_of::<MadtEntry>()) <= end {
        let e = p as *const MadtEntry;
        let etype = read_unaligned(addr_of!((*e).entry_type));
        let elen = read_unaligned(addr_of!((*e).length)) as usize;
        if elen < 2 {
            break;
        }
        if etype == 0 && elen >= 8 {
            let flags = *p.add(4);
            if (flags & 1) != 0 {
                MADT_CPU_COUNT += 1;
            }
        } else if etype == 1 && elen >= 12 {
            MADT_IOAPIC_ADDR = read_unaligned(p.add(4) as *const u32);
        } else if etype == 5 && elen >= 12 {
            MADT_LAPIC_ADDR = read_unaligned(p.add(4) as *const u64) as u32;
        }
        p = p.add(elen);
    }
    log_printf(
        b"[OK] MADT parsed (cpus=%u lapic=%x ioapic=%x)\n\0".as_ptr(),
        MADT_CPU_COUNT,
        MADT_LAPIC_ADDR,
        MADT_IOAPIC_ADDR,
    );
}

#[no_mangle]
pub unsafe extern "C" fn acpi_init() {
    let bi = boot_info_get();
    HHDM = if bi.is_null() { 0 } else { (*bi).hhdm_offset };
    let rsdp_phys = boot_rsdp();
    if rsdp_phys.is_null() {
        log_write(b"[ACPI] RSDP not found\n\0".as_ptr());
        return;
    }
    let rp = (rsdp_phys as u64) & !0xFFFu64;
    vmm_map(rp + HHDM, rp, 0x3);
    let r = ((rsdp_phys as u64) + HHDM) as *const Rsdp;
    if !checksum_ok(r as *const c_void, 20) {
        log_write(b"[ACPI] RSDP checksum invalid\n\0".as_ptr());
        return;
    }
    let xsdt_phys = if read_unaligned(addr_of!((*r).revision)) >= 2
        && read_unaligned(addr_of!((*r).xsdt_address)) != 0
    {
        read_unaligned(addr_of!((*r).xsdt_address))
    } else {
        read_unaligned(addr_of!((*r).rsdt_address)) as u64
    };
    vmm_map((xsdt_phys & !0xFFFu64) + HHDM, xsdt_phys & !0xFFFu64, 0x3);
    XSDT = (xsdt_phys + HHDM) as *mut SdtHeader;
    if XSDT.is_null() || !checksum_ok(XSDT as *const c_void, read_unaligned(addr_of!((*XSDT).length)) as usize) {
        log_write(b"[ACPI] XSDT/RSDT invalid\n\0".as_ptr());
        XSDT = core::ptr::null_mut();
        return;
    }
    let esz = entry_size();
    SDT_COUNT = (read_unaligned(addr_of!((*XSDT).length)) - core::mem::size_of::<SdtHeader>() as u32) / esz;
    log_printf(b"[OK] ACPI initialized (%u tables)\n\0".as_ptr(), SDT_COUNT);
    let m = acpi_find_sdt(b"APIC\0".as_ptr()) as *const Madt;
    if !m.is_null() {
        parse_madt(m);
    }
}

#[no_mangle]
pub unsafe extern "C" fn acpi_find_sdt(sig: *const u8) -> *mut c_void {
    if XSDT.is_null() {
        return core::ptr::null_mut();
    }
    let esz = entry_size();
    let mut i: u32 = 0;
    while i < SDT_COUNT {
        let addr = entry_addr(i, esz);
        vmm_map((addr & !0xFFFu64) + HHDM, addr & !0xFFFu64, 0x3);
        let h = (addr + HHDM) as *const SdtHeader;
        let s = read_unaligned(addr_of!((*h).signature));
        let mut j: usize = 0;
        let mut matched = true;
        while j < 4 {
            if s[j] != *sig.add(j) {
                matched = false;
                break;
            }
            j += 1;
        }
        if matched {
            return h as *mut c_void;
        }
        i += 1;
    }
    core::ptr::null_mut()
}

#[no_mangle]
pub unsafe extern "C" fn acpi_dump() {
    if XSDT.is_null() {
        log_write(b"ACPI: unavailable\n\0".as_ptr());
        return;
    }
    log_printf(b"ACPI tables (%u):\n\0".as_ptr(), SDT_COUNT);
    let esz = entry_size();
    let mut i: u32 = 0;
    while i < SDT_COUNT {
        let addr = entry_addr(i, esz);
        vmm_map((addr & !0xFFFu64) + HHDM, addr & !0xFFFu64, 0x3);
        let h = (addr + HHDM) as *const SdtHeader;
        let s = read_unaligned(addr_of!((*h).signature));
        let mut sig = [0u8; 5];
        sig[0] = s[0];
        sig[1] = s[1];
        sig[2] = s[2];
        sig[3] = s[3];
        sig[4] = 0;
        log_printf(
            b" - %s len=%u\n\0".as_ptr(),
            sig.as_ptr(),
            read_unaligned(addr_of!((*h).length)),
        );
        i += 1;
    }
    if MADT_FOUND {
        log_printf(
            b"MADT: cpus=%u lapic=%x ioapic=%x\n\0".as_ptr(),
            MADT_CPU_COUNT,
            MADT_LAPIC_ADDR,
            MADT_IOAPIC_ADDR,
        );
    }
}

#[no_mangle]
pub unsafe extern "C" fn acpi_madt_lapic() -> u32 {
    MADT_LAPIC_ADDR
}

#[no_mangle]
pub unsafe extern "C" fn acpi_madt_ioapic() -> u32 {
    MADT_IOAPIC_ADDR
}

#[no_mangle]
pub unsafe extern "C" fn acpi_madt_cpus() -> u32 {
    MADT_CPU_COUNT
}
