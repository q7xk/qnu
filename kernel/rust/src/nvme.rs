// kernel/rust/src/nvme.rs: NVMe controller driver (nvme_read, nvme_write, nvme_init).
use core::ffi::c_void;
use core::sync::atomic::{compiler_fence, Ordering};
use crate::blk::BlkDev;

const PAGE: usize = 4096;
const NVME_CC: u32 = 0x14;
const NVME_CSTS: u32 = 0x1C;
const NVME_AQA: u32 = 0x24;
const NVME_ASQ: u32 = 0x28;
const NVME_ACQ: u32 = 0x30;
const NVME_CAP: u32 = 0x00;
const NVME_CC_EN: u32 = 1 << 0;
const NVME_CSTS_RDY: u32 = 1 << 0;

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct NvmeSqe {
    opcode: u32,
    flags: u32,
    cid: u16,
    nsid: u16,
    rsv0: u64,
    mptr: u64,
    prp1: u64,
    prp2: u64,
    cdw10: u32,
    cdw11: u32,
    cdw12: u32,
    cdw13: u32,
    cdw14: u32,
    cdw15: u32,
}

#[repr(C)]
struct NvmeCqe {
    result: u32,
    rsv0: u32,
    sqhead: u16,
    sqid: u16,
    cid: u16,
    status: u16,
}

#[repr(C)]
struct NvmeCtrl {
    mmio: *mut u32,
    asq: *mut NvmeSqe,
    iosq: *mut NvmeSqe,
    acq: *mut NvmeCqe,
    iocq: *mut NvmeCqe,
    dma: *mut u8,
    asq_tail: u16,
    acq_head: u16,
    iosq_tail: u16,
    iocq_head: u16,
    aq_id: u16,
    nsid: u32,
    cid: u32,
    bounce: *mut u8,
    dstrd: u32,
    mphys: u64,
    admin_ok: i32,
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
    fn kmalloc(size: usize) -> *mut u8;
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

static mut NVME_DEVS: [BlkDev; 8] = [EMPTY_BLK; 8];
static mut NVME_COUNT: usize = 0;
static mut HHDM: u64 = 0;

#[inline]
unsafe fn rd32(m: *mut u32, off: u32) -> u32 {
    core::ptr::read_volatile(m.add((off / 4) as usize))
}

#[inline]
unsafe fn wr32(m: *mut u32, off: u32, v: u32) {
    core::ptr::write_volatile(m.add((off / 4) as usize), v);
}

#[inline]
unsafe fn wr64(m: *mut u32, off: u32, v: u64) {
    core::ptr::write_volatile(m.add((off / 4) as usize), v as u32);
    core::ptr::write_volatile(m.add((off / 4) as usize + 1), (v >> 32) as u32);
}

unsafe fn nvme_wait_rdy(c: *mut NvmeCtrl, want: u32) -> i32 {
    for _ in 0..1_000_000 {
        let csts = rd32((*c).mmio, NVME_CSTS);
        if (csts & NVME_CSTS_RDY) == want {
            return 0;
        }
    }
    -1
}

#[inline]
unsafe fn db_sq(c: *mut NvmeCtrl, qid: u16) -> u32 {
    0x1000 + (qid as u32 * 2) * (*c).dstrd
}

#[inline]
unsafe fn db_cq(c: *mut NvmeCtrl, qid: u16) -> u32 {
    0x1000 + (qid as u32 * 2 + 1) * (*c).dstrd
}

unsafe fn nvme_admin(c: *mut NvmeCtrl, cmd: *const NvmeSqe) -> i32 {
    let slot = ((*c).asq_tail % 64) as usize;
    *(*c).asq.add(slot) = *cmd;
    (*(*c).asq.add(slot)).cid = (*c).cid as u16;
    (*c).cid += 1;
    compiler_fence(Ordering::SeqCst);
    (*c).asq_tail = ((*c).asq_tail + 1) % 64;
    wr32((*c).mmio, db_sq(c, 0), (*c).asq_tail as u32);
    for _ in 0..1_000_000 {
        let cq = (*c).acq.add(((*c).acq_head % 64) as usize);
        if core::ptr::read_volatile(&(*cq).cid) == ((*c).cid - 1) as u16 {
            let st = core::ptr::read_volatile(&(*cq).status) >> 1;
            (*c).acq_head = ((*c).acq_head + 1) % 64;
            wr32((*c).mmio, db_cq(c, 0), (*c).acq_head as u32);
            return if st == 0 { 0 } else { -1 };
        }
    }
    -1
}

unsafe fn nvme_set_features(c: *mut NvmeCtrl, fid: u8, cdw11: u32) -> i32 {
    let mut cmd: NvmeSqe = core::mem::zeroed();
    cmd.opcode = 0x09;
    cmd.cdw10 = fid as u32;
    cmd.cdw11 = cdw11;
    nvme_admin(c, &cmd)
}

unsafe fn nvme_rw(c: *mut NvmeCtrl, lba: u64, count: u32, buf: *mut u8, write: bool) -> i32 {
    for i in 0..count {
        if write {
            core::ptr::copy_nonoverlapping(buf.add((i as usize) * 512), (*c).bounce, 512);
        }
        let phys = ((*c).bounce as u64).wrapping_sub(HHDM);
        let mut cmd: NvmeSqe = core::mem::zeroed();
        cmd.opcode = if write { 1 } else { 2 };
        cmd.nsid = (*c).nsid as u16;
        cmd.prp1 = phys;
        let cur = lba + i as u64;
        cmd.cdw10 = cur as u32;
        cmd.cdw11 = (cur >> 32) as u32;
        cmd.cdw12 = 0;

        let slot = ((*c).iosq_tail % 64) as usize;
        *(*c).iosq.add(slot) = cmd;
        let cid = (*c).cid as u16;
        (*(*c).iosq.add(slot)).cid = cid;
        (*c).cid += 1;
        compiler_fence(Ordering::SeqCst);
        (*c).iosq_tail = ((*c).iosq_tail + 1) % 64;
        wr32((*c).mmio, db_sq(c, 1), (*c).iosq_tail as u32);

        let mut ok = false;
        for _ in 0..1_000_000 {
            let cq = (*c).iocq.add(((*c).iocq_head % 64) as usize);
            let cq_cid = core::ptr::read_volatile(&(*cq).cid);
            let cq_status = core::ptr::read_volatile(&(*cq).status);
            if cq_cid == cid && (cq_status & 1) == 1 {
                let st = cq_status >> 1;
                (*c).iocq_head = ((*c).iocq_head + 1) % 64;
                wr32((*c).mmio, db_cq(c, 1), (*c).iocq_head as u32);
                if !write {
                    core::ptr::copy_nonoverlapping((*c).bounce, buf.add((i as usize) * 512), 512);
                }
                if st != 0 {
                    return -1;
                }
                ok = true;
                break;
            }
        }
        if !ok {
            return -1;
        }
    }
    0
}

unsafe extern "C" fn nvme_read(d: *mut BlkDev, lba: u64, count: u32, buf: *mut c_void) -> i32 {
    nvme_rw((*d).priv_data as *mut NvmeCtrl, lba, count, buf as *mut u8, false)
}

unsafe extern "C" fn nvme_write(d: *mut BlkDev, lba: u64, count: u32, buf: *const c_void) -> i32 {
    nvme_rw((*d).priv_data as *mut NvmeCtrl, lba, count, buf as *mut u8, true)
}

#[no_mangle]
pub unsafe extern "C" fn nvme_init() {
    HHDM = (*boot_info_get()).hhdm_offset;
    NVME_COUNT = 0;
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
                if !(cclass == 0x01 && sub == 0x08 && progif == 0x02) {
                    continue;
                }
                let bar0 = pci_read32(bus, dev, func, 0x10);
                if (bar0 & 1) != 0 {
                    continue;
                }
                let mmio = (bar0 as u64) & !0xFu64;
                vmm_map(mmio, mmio, 0x3);
                if NVME_COUNT >= 8 {
                    break;
                }
                let c = kmalloc(core::mem::size_of::<NvmeCtrl>()) as *mut NvmeCtrl;
                if c.is_null() {
                    continue;
                }
                core::ptr::write_bytes(c as *mut u8, 0, core::mem::size_of::<NvmeCtrl>());
                (*c).mmio = mmio as *mut u32;
                (*c).nsid = 1;
                (*c).aq_id = 1;
                (*c).dstrd = 4 << (rd32((*c).mmio, NVME_CAP + 4) & 0xF);

                let mut cc = rd32((*c).mmio, NVME_CC);
                wr32((*c).mmio, NVME_CC, cc & !NVME_CC_EN);
                nvme_wait_rdy(c, 0);

                let mem = pmm_alloc_pages(8);
                if mem.is_null() {
                    continue;
                }
                core::ptr::write_bytes(mem, 0, 8 * PAGE);
                let mphys = (mem as u64).wrapping_sub(HHDM);
                (*c).asq = mem as *mut NvmeSqe;
                (*c).acq = mem.add(PAGE) as *mut NvmeCqe;
                (*c).iosq = mem.add(2 * PAGE) as *mut NvmeSqe;
                (*c).iocq = mem.add(3 * PAGE) as *mut NvmeCqe;
                (*c).dma = mem.add(4 * PAGE);
                (*c).bounce = mem.add(5 * PAGE);

                wr32((*c).mmio, NVME_AQA, 63 | (63 << 16));
                wr64((*c).mmio, NVME_ASQ, mphys);
                wr64((*c).mmio, NVME_ACQ, mphys + PAGE as u64);

                cc = rd32((*c).mmio, NVME_CC);
                cc &= !(0xF << 4);
                cc |= (6 << 4) | (4 << 20) | NVME_CC_EN;
                wr32((*c).mmio, NVME_CC, cc);
                if nvme_wait_rdy(c, 1) < 0 {
                    log_write(b"[nvme] not ready\n\0".as_ptr());
                    continue;
                }

                let mut idcmd: NvmeSqe = core::mem::zeroed();
                idcmd.opcode = 0x06;
                idcmd.prp1 = ((*c).dma as u64).wrapping_sub(HHDM);
                idcmd.cdw10 = 1;
                nvme_admin(c, &idcmd);

                nvme_set_features(c, 0x07, 0);
                nvme_set_features(c, 0x08, 0);

                let mut cq: NvmeSqe = core::mem::zeroed();
                cq.opcode = 0x05;
                cq.prp1 = mphys + (3 * PAGE) as u64;
                cq.cdw10 = 1 | (63 << 16);
                cq.cdw11 = 1;
                nvme_admin(c, &cq);

                let mut sq: NvmeSqe = core::mem::zeroed();
                sq.opcode = 0x01;
                sq.prp1 = mphys + (2 * PAGE) as u64;
                sq.cdw10 = 1 | (63 << 16);
                sq.cdw11 = 1 | (1 << 16);
                nvme_admin(c, &sq);

                let d = &mut NVME_DEVS[NVME_COUNT];
                d.name = [0; 16];
                d.name[0] = b'n';
                d.name[1] = b'v';
                d.name[2] = b'm';
                d.name[3] = b'e';
                d.name[4] = b'0' + (NVME_COUNT as u8);
                d.sectors = 0;
                d.read = Some(nvme_read);
                d.write = Some(nvme_write);
                d.priv_data = c as *mut c_void;
                blk_register(d as *mut BlkDev);
                NVME_COUNT += 1;
                log_printf(
                    b"[OK] NVMe initialized (%s)\n\0".as_ptr(),
                    d.name.as_ptr(),
                );
            }
        }
    }
    if NVME_COUNT == 0 {
        log_write(b"[NVMe] no NVMe devices\n\0".as_ptr());
    }
}
