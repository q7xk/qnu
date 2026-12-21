use core::ffi::c_void;
use crate::blk::BlkDev;

const PAGE: usize = 4096;
const HBA_PxCMD_ST: u32 = 0x0001;
const HBA_PxCMD_FRE: u32 = 0x0010;
const HBA_PxCMD_FR: u32 = 0x4000;
const HBA_PxCMD_CR: u32 = 0x8000;
const HBA_PxIS_TFES: u32 = 1 << 30;
const ATA_CMD_READ_DMA_EXT: u8 = 0x25;
const ATA_CMD_WRITE_DMA_EXT: u8 = 0x35;

#[repr(C, packed)]
struct HbaPrdt {
    dba: u32,
    dbau: u32,
    rsv0: u32,
    dbc: u32,
}

#[repr(C, packed)]
struct HbaCmdTable {
    fis: [u8; 64],
    atapi: [u8; 16],
    rsv: [u8; 48],
    prdt: [HbaPrdt; 8],
}

#[repr(C, packed)]
struct HbaCmdHeader {
    flags: u16,
    prdtl: u16,
    prdbc: u32,
    ctba: u32,
    ctbau: u32,
    rsv1: [u32; 4],
}

#[repr(C)]
struct HbaPort {
    clb: u32,
    clbu: u32,
    fb: u32,
    fbu: u32,
    is: u32,
    ie: u32,
    cmd: u32,
    rsv0: u32,
    tfd: u32,
    sig: u32,
    ssts: u32,
    sctl: u32,
    serr: u32,
    sact: u32,
    ci: u32,
    sntf: u32,
    fbs: u32,
    rsv1: [u32; 11],
    vendor: [u32; 4],
}

#[repr(C)]
struct HbaMem {
    cap: u32,
    ghc: u32,
    is: u32,
    pi: u32,
    vs: u32,
    ccc_ctl: u32,
    ccc_pts: u32,
    em_loc: u32,
    em_ctl: u32,
    cap2: u32,
    bohc: u32,
    rsv: [u8; 0x100 - 0x2C],
    ports: [HbaPort; 32],
}

#[repr(C)]
struct AhciPort {
    port: *mut HbaPort,
    cmdlst: *mut HbaCmdHeader,
    fis: *mut u8,
    cmdtbl: *mut HbaCmdTable,
    dma: *mut u8,
    dma_phys: u32,
}

#[repr(C)]
struct BootInfo {
    memory_map_entries: u64,
    usable_memory: u64,
    total_memory: u64,
    hhdm_offset: u64,
}

extern "C" {
    fn boot_info_get() -> *const BootInfo;
    fn pci_read32(bus: u8, dev: u8, func: u8, off: u8) -> u32;
    fn vmm_map(virt: u64, phys: u64, flags: u64);
    fn pmm_alloc_pages(n: usize) -> *mut u8;
    fn blk_register(dev: *mut BlkDev) -> i32;
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

const EMPTY_BLK: BlkDev = BlkDev {
    name: [0; 16],
    sectors: 0,
    read: None,
    write: None,
    priv_data: core::ptr::null_mut(),
};

const EMPTY_PORT: AhciPort = AhciPort {
    port: core::ptr::null_mut(),
    cmdlst: core::ptr::null_mut(),
    fis: core::ptr::null_mut(),
    cmdtbl: core::ptr::null_mut(),
    dma: core::ptr::null_mut(),
    dma_phys: 0,
};

static mut AHCI_DEVS: [BlkDev; 8] = [EMPTY_BLK; 8];
static mut PORTS: [AhciPort; 8] = [EMPTY_PORT; 8];
static mut AHCI_COUNT: usize = 0;
static mut HHDM: u64 = 0;

unsafe fn stop_port(p: *mut HbaPort) {
    let mut cmd = core::ptr::read_volatile(&(*p).cmd);
    cmd &= !(HBA_PxCMD_ST | HBA_PxCMD_FRE);
    core::ptr::write_volatile(&mut (*p).cmd, cmd);
    let mut s = 0;
    while (core::ptr::read_volatile(&(*p).cmd) & (HBA_PxCMD_FR | HBA_PxCMD_CR)) != 0
        && s < 100_000
    {
        s += 1;
    }
}

unsafe fn start_port(p: *mut HbaPort) {
    let mut s = 0;
    while (core::ptr::read_volatile(&(*p).cmd) & HBA_PxCMD_CR) != 0 && s < 100_000 {
        s += 1;
    }
    let mut cmd = core::ptr::read_volatile(&(*p).cmd);
    cmd |= HBA_PxCMD_FRE | HBA_PxCMD_ST;
    core::ptr::write_volatile(&mut (*p).cmd, cmd);
}

unsafe fn ahci_rw(
    port: *mut HbaPort,
    cmdlst: *mut HbaCmdHeader,
    cmdtbl: *mut HbaCmdTable,
    dma: *mut u8,
    lba: u64,
    count: u32,
    write: bool,
) -> i32 {
    let hdr = cmdlst;
    (*hdr).flags = 5 | if write { 0x40 } else { 0 };
    (*hdr).prdtl = 1;
    let ct_phys = (cmdtbl as u64).wrapping_sub(HHDM);
    (*hdr).ctba = ct_phys as u32;
    (*hdr).ctbau = (ct_phys >> 32) as u32;

    core::ptr::write_bytes(cmdtbl as *mut u8, 0, core::mem::size_of::<HbaCmdTable>());
    (*cmdtbl).fis[0] = 0x27;
    (*cmdtbl).fis[1] = 0x80;
    (*cmdtbl).fis[2] = if write {
        ATA_CMD_WRITE_DMA_EXT
    } else {
        ATA_CMD_READ_DMA_EXT
    };
    (*cmdtbl).fis[3] = 0;
    (*cmdtbl).fis[4] = (lba & 0xFF) as u8;
    (*cmdtbl).fis[5] = ((lba >> 8) & 0xFF) as u8;
    (*cmdtbl).fis[6] = ((lba >> 16) & 0xFF) as u8;
    (*cmdtbl).fis[7] = 0x40;
    (*cmdtbl).fis[8] = ((lba >> 24) & 0xFF) as u8;
    (*cmdtbl).fis[9] = ((lba >> 32) & 0xFF) as u8;
    (*cmdtbl).fis[10] = ((lba >> 40) & 0xFF) as u8;
    (*cmdtbl).fis[12] = (count & 0xFF) as u8;
    (*cmdtbl).fis[13] = ((count >> 8) & 0xFF) as u8;

    if count == 0 {
        return 0;
    }
    let bytes = count * 512;
    let data_phys = (dma as u64).wrapping_sub(HHDM);
    (*cmdtbl).prdt[0].dba = data_phys as u32;
    (*cmdtbl).prdt[0].dbau = (data_phys >> 32) as u32;
    (*cmdtbl).prdt[0].rsv0 = 0;
    (*cmdtbl).prdt[0].dbc = bytes - 1;

    core::ptr::write_volatile(&mut (*port).is, 0xFFFF_FFFF);
    core::ptr::write_volatile(&mut (*port).serr, 0xFFFF_FFFF);
    core::ptr::write_volatile(&mut (*port).ci, 1);

    let mut s = 0;
    while (core::ptr::read_volatile(&(*port).ci) & 1) != 0 && s < 1_000_000 {
        if (core::ptr::read_volatile(&(*port).is) & HBA_PxIS_TFES) != 0 {
            log_write(b"[ahci] task file error\n\0".as_ptr());
            return -1;
        }
        s += 1;
    }
    if (core::ptr::read_volatile(&(*port).is) & HBA_PxIS_TFES) != 0 {
        return -1;
    }
    0
}

unsafe extern "C" fn ahci_read(d: *mut BlkDev, lba: u64, count: u32, buf: *mut c_void) -> i32 {
    let p = (*d).priv_data as *mut AhciPort;
    let b = buf as *mut u8;
    for i in 0..count {
        if ahci_rw((*p).port, (*p).cmdlst, (*p).cmdtbl, (*p).dma, lba + i as u64, 1, false) < 0 {
            return -1;
        }
        core::ptr::copy_nonoverlapping((*p).dma, b.add((i as usize) * 512), 512);
    }
    0
}

unsafe extern "C" fn ahci_write(d: *mut BlkDev, lba: u64, count: u32, buf: *const c_void) -> i32 {
    let p = (*d).priv_data as *mut AhciPort;
    let b = buf as *const u8;
    for i in 0..count {
        core::ptr::copy_nonoverlapping(b.add((i as usize) * 512), (*p).dma, 512);
        if ahci_rw((*p).port, (*p).cmdlst, (*p).cmdtbl, (*p).dma, lba + i as u64, 1, true) < 0 {
            return -1;
        }
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn ahci_init() {
    HHDM = (*boot_info_get()).hhdm_offset;
    AHCI_COUNT = 0;
    for bus in 0..=255u8 {
        for dev in 0..32u8 {
            for func in 0..8u8 {
                let id = pci_read32(bus, dev, func, 0);
                if (id & 0xFFFF) == 0xFFFF {
                    continue;
                }
                let cls = pci_read32(bus, dev, func, 0x08);
                let cclass = ((cls >> 24) & 0xFF) as u8;
                let sub = ((cls >> 16) & 0xFF) as u8;
                let progif = ((cls >> 8) & 0xFF) as u8;
                if !(cclass == 0x01 && sub == 0x06 && progif == 0x01) {
                    continue;
                }
                let bar5 = pci_read32(bus, dev, func, 0x24);
                if (bar5 & 1) != 0 {
                    continue;
                }
                let mmio = (bar5 as u64) & !0xFu64;
                /* Map at HHDM VA (kernel half): identity VAs are not
                 * present under user CR3s, and driver entry points run
                 * in syscall context with the user address space loaded. */
                vmm_map(mmio + HHDM, mmio, 0x3);
                let hba = (mmio + HHDM) as *mut HbaMem;
                let ghc = core::ptr::read_volatile(&(*hba).ghc);
                core::ptr::write_volatile(&mut (*hba).ghc, ghc | (1 << 31));
                let pi = core::ptr::read_volatile(&(*hba).pi);
                for port in 0..32usize {
                    if (pi & (1 << port)) == 0 {
                        continue;
                    }
                    let p = &mut (*hba).ports[port] as *mut HbaPort;
                    let ssts = core::ptr::read_volatile(&(*p).ssts);
                    if (ssts & 0xF) != 3 {
                        continue;
                    }
                    stop_port(p);
                    let mem = pmm_alloc_pages(4);
                    if mem.is_null() {
                        continue;
                    }
                    let mphys = (mem as u64).wrapping_sub(HHDM);
                    let cmdlst = mem as *mut HbaCmdHeader;
                    let fis = mem.add(PAGE);
                    let cmdtbl = mem.add(2 * PAGE) as *mut HbaCmdTable;
                    let dma = mem.add(3 * PAGE);
                    core::ptr::write_bytes(mem, 0, 2 * PAGE);
                    core::ptr::write_volatile(&mut (*p).clb, mphys as u32);
                    core::ptr::write_volatile(&mut (*p).clbu, (mphys >> 32) as u32);
                    core::ptr::write_volatile(&mut (*p).fb, (mphys + PAGE as u64) as u32);
                    core::ptr::write_volatile(&mut (*p).fbu, ((mphys + PAGE as u64) >> 32) as u32);
                    (*cmdlst).ctba = (mphys + (2 * PAGE) as u64) as u32;
                    (*cmdlst).ctbau = ((mphys + (2 * PAGE) as u64) >> 32) as u32;
                    start_port(p);
                    if AHCI_COUNT >= 8 {
                        break;
                    }
                    let d = &mut AHCI_DEVS[AHCI_COUNT];
                    let ap = &mut PORTS[AHCI_COUNT];
                    ap.port = p;
                    ap.cmdlst = cmdlst;
                    ap.fis = fis;
                    ap.cmdtbl = cmdtbl;
                    ap.dma = dma;
                    ap.dma_phys = 0;
                    d.name = [0; 16];
                    d.name[0] = b's';
                    d.name[1] = b'a';
                    d.name[2] = b't';
                    d.name[3] = b'a';
                    d.name[4] = b'0' + (AHCI_COUNT as u8);
                    d.sectors = 0;
                    d.read = Some(ahci_read);
                    d.write = Some(ahci_write);
                    d.priv_data = ap as *mut AhciPort as *mut c_void;
                    blk_register(d as *mut BlkDev);
                    AHCI_COUNT += 1;
                    log_printf(
                        b"[OK] AHCI SATA device %s port=%d\n\0".as_ptr(),
                        d.name.as_ptr(),
                        port as i32,
                    );
                }
            }
        }
    }
    if AHCI_COUNT == 0 {
        log_write(b"[AHCI] no AHCI SATA devices\n\0".as_ptr());
    } else {
        log_printf(
            b"[OK] AHCI initialized (%d devices)\n\0".as_ptr(),
            AHCI_COUNT as i32,
        );
    }
}
