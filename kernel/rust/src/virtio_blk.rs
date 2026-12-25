// kernel/rust/src/virtio_blk.rs: virtio-blk disk driver (vb_read, vb_write, virtio_blk_init).
use core::ffi::c_void;
use core::sync::atomic::{compiler_fence, Ordering};
use crate::blk::BlkDev;

const VIRTIO_VENDOR: u32 = 0x1AF4;
const VIRTIO_BLK_DEV: u32 = 0x1001;
const VRING_ALIGN: usize = 4096;
const PAGE: usize = 4096;

const VIRTIO_PCI_HOST_FEATURES: u16 = 0x00;
const VIRTIO_PCI_GUEST_FEATURES: u16 = 0x04;
const VIRTIO_PCI_QUEUE_PFN: u16 = 0x08;
const VIRTIO_PCI_QUEUE_NUM: u16 = 0x0C;
const VIRTIO_PCI_QUEUE_SEL: u16 = 0x0E;
const VIRTIO_PCI_QUEUE_NOTIFY: u16 = 0x10;
const VIRTIO_PCI_STATUS: u16 = 0x12;
const VIRTIO_STATUS_ACK: u8 = 1;
const VIRTIO_STATUS_DRIVER: u8 = 2;
const VIRTIO_STATUS_DRIVER_OK: u8 = 4;

const VRING_DESC_F_NEXT: u16 = 1;
const VRING_DESC_F_WRITE: u16 = 2;
const VIRTIO_BLK_T_IN: u32 = 0;
const VIRTIO_BLK_T_OUT: u32 = 1;

#[repr(C, packed)]
struct VringDesc {
    addr: u64,
    len: u32,
    flags: u16,
    next: u16,
}

#[repr(C)]
struct VringAvail {
    flags: u16,
    idx: u16,
    ring: [u16; 0],
}

#[repr(C, packed)]
struct VringUsedElem {
    id: u32,
    len: u32,
}

#[repr(C)]
struct VringUsed {
    flags: u16,
    idx: u16,
    ring: [VringUsedElem; 0],
}

#[repr(C, packed)]
struct VirtioBlkReq {
    req_type: u32,
    reserved: u32,
    sector: u64,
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
    fn pmm_alloc_page() -> *mut u8;
    fn pmm_free_page(p: *mut u8);
    fn pmm_alloc_pages(n: usize) -> *mut u8;
    fn blk_register(dev: *mut BlkDev) -> i32;
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

static mut VDEV: BlkDev = BlkDev {
    name: [0; 16],
    sectors: 0,
    read: None,
    write: None,
    priv_data: core::ptr::null_mut(),
};
static mut IOBASE: u16 = 0;
static mut NUM: u16 = 0;
static mut DESC: *mut VringDesc = core::ptr::null_mut();
static mut AVAIL: *mut VringAvail = core::ptr::null_mut();
static mut USED: *mut VringUsed = core::ptr::null_mut();
static mut LAST_USED: u16 = 0;
static mut HHDM: u64 = 0;

#[inline]
unsafe fn inb(port: u16) -> u8 {
    let val: u8;
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!("in al, dx", out("al") val, in("dx") port, options(nomem, nostack));
    #[cfg(not(target_arch = "x86_64"))]
    {
        let _ = port;
        val = 0;
    }
    val
}

#[inline]
unsafe fn inw(port: u16) -> u16 {
    let val: u16;
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!("in ax, dx", out("ax") val, in("dx") port, options(nomem, nostack));
    #[cfg(not(target_arch = "x86_64"))]
    {
        let _ = port;
        val = 0;
    }
    val
}

#[inline]
unsafe fn inl(port: u16) -> u32 {
    let val: u32;
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!("in eax, dx", out("eax") val, in("dx") port, options(nomem, nostack));
    #[cfg(not(target_arch = "x86_64"))]
    {
        let _ = port;
        val = 0;
    }
    val
}

#[inline]
unsafe fn outb(port: u16, val: u8) {
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!("out dx, al", in("dx") port, in("al") val, options(nomem, nostack));
    #[cfg(not(target_arch = "x86_64"))]
    let _ = (port, val);
}

#[inline]
unsafe fn outw(port: u16, val: u16) {
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!("out dx, ax", in("dx") port, in("ax") val, options(nomem, nostack));
    #[cfg(not(target_arch = "x86_64"))]
    let _ = (port, val);
}

#[inline]
unsafe fn outl(port: u16, val: u32) {
    #[cfg(target_arch = "x86_64")]
    core::arch::asm!("out dx, eax", in("dx") port, in("eax") val, options(nomem, nostack));
    #[cfg(not(target_arch = "x86_64"))]
    let _ = (port, val);
}

unsafe fn virtio_transfer(sector: u64, count: u32, buf: *mut u8, is_write: bool) -> i32 {
    for i in 0..count {
        let databuf = pmm_alloc_page();
        if databuf.is_null() {
            return -1;
        }
        if is_write {
            core::ptr::copy_nonoverlapping(buf.add((i as usize) * 512), databuf, 512);
        }
        let data_phys = (databuf as u64).wrapping_sub(HHDM);
        let req = pmm_alloc_page() as *mut VirtioBlkReq;
        if req.is_null() {
            pmm_free_page(databuf);
            return -1;
        }
        let status = pmm_alloc_page();
        if status.is_null() {
            pmm_free_page(databuf);
            pmm_free_page(req as *mut u8);
            return -1;
        }
        (*req).req_type = if is_write {
            VIRTIO_BLK_T_OUT
        } else {
            VIRTIO_BLK_T_IN
        };
        (*req).reserved = 0;
        (*req).sector = sector + i as u64;
        *status = 0xFF;

        let req_phys = (req as u64).wrapping_sub(HHDM);
        let status_phys = (status as u64).wrapping_sub(HHDM);

        (*DESC.add(0)).addr = req_phys;
        (*DESC.add(0)).len = core::mem::size_of::<VirtioBlkReq>() as u32;
        (*DESC.add(0)).flags = VRING_DESC_F_NEXT;
        (*DESC.add(0)).next = 1;

        (*DESC.add(1)).addr = data_phys;
        (*DESC.add(1)).len = 512;
        (*DESC.add(1)).flags = (if is_write { 0 } else { VRING_DESC_F_WRITE }) | VRING_DESC_F_NEXT;
        (*DESC.add(1)).next = 2;

        (*DESC.add(2)).addr = status_phys;
        (*DESC.add(2)).len = 1;
        (*DESC.add(2)).flags = VRING_DESC_F_WRITE;
        (*DESC.add(2)).next = 0;

        let idx = (*AVAIL).idx;
        let ring_ptr = (*AVAIL).ring.as_mut_ptr();
        *ring_ptr.add((idx % NUM) as usize) = 0;
        compiler_fence(Ordering::SeqCst);
        (*AVAIL).idx = idx.wrapping_add(1);
        compiler_fence(Ordering::SeqCst);
        outw(IOBASE + VIRTIO_PCI_QUEUE_NOTIFY, 0);

        let mut spin = 0u32;
        while core::ptr::read_volatile(&(*USED).idx) == LAST_USED && spin < 1_000_000 {
            spin += 1;
        }
        let u_idx = core::ptr::read_volatile(&(*USED).idx);
        if u_idx != LAST_USED {
            LAST_USED = u_idx;
        }
        if !is_write {
            core::ptr::copy_nonoverlapping(databuf, buf.add((i as usize) * 512), 512);
        }
        pmm_free_page(status);
        pmm_free_page(req as *mut u8);
        pmm_free_page(databuf);
        if spin >= 1_000_000 {
            return -1;
        }
    }
    0
}

unsafe extern "C" fn vb_read(_d: *mut BlkDev, lba: u64, count: u32, buf: *mut c_void) -> i32 {
    virtio_transfer(lba, count, buf as *mut u8, false)
}

unsafe extern "C" fn vb_write(_d: *mut BlkDev, lba: u64, count: u32, buf: *const c_void) -> i32 {
    virtio_transfer(lba, count, buf as *mut u8, true)
}

#[no_mangle]
pub unsafe extern "C" fn virtio_blk_init() {
    let mut found = false;
    let mut bus = 0u8;
    let mut dev = 0u8;
    for b in 0..=255u8 {
        for d in 0..32u8 {
            let id = pci_read32(b, d, 0, 0);
            if (id & 0xFFFF) as u32 == VIRTIO_VENDOR && ((id >> 16) & 0xFFFF) == VIRTIO_BLK_DEV {
                bus = b;
                dev = d;
                found = true;
                break;
            }
        }
        if found {
            break;
        }
    }
    if !found {
        log_write(b"[virtio-blk] no virtio-blk-pci device\n\0".as_ptr());
        return;
    }
    let bar0 = pci_read32(bus, dev, 0, 0x10);
    if (bar0 & 1) == 0 {
        log_write(
            b"[virtio-blk] BAR0 not IO space; modern virtio not yet supported\n\0".as_ptr(),
        );
        return;
    }
    IOBASE = (bar0 & !3u32) as u16;
    HHDM = (*boot_info_get()).hhdm_offset;
    outb(IOBASE + VIRTIO_PCI_STATUS, 0);
    outb(IOBASE + VIRTIO_PCI_STATUS, VIRTIO_STATUS_ACK);
    outb(
        IOBASE + VIRTIO_PCI_STATUS,
        VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER,
    );
    let _hf = inl(IOBASE + VIRTIO_PCI_HOST_FEATURES);
    outl(IOBASE + VIRTIO_PCI_GUEST_FEATURES, 0);
    outw(IOBASE + VIRTIO_PCI_QUEUE_SEL, 0);
    NUM = inw(IOBASE + VIRTIO_PCI_QUEUE_NUM);
    if NUM == 0 {
        NUM = 8;
    }
    let q = pmm_alloc_pages(2);
    if q.is_null() {
        log_write(b"[virtio-blk] no queue mem\n\0".as_ptr());
        return;
    }
    let qphys = (q as u64).wrapping_sub(HHDM);
    DESC = q as *mut VringDesc;
    AVAIL = q.add(core::mem::size_of::<VringDesc>() * NUM as usize) as *mut VringAvail;
    USED = q.add(VRING_ALIGN) as *mut VringUsed;
    LAST_USED = 0;
    outl(IOBASE + VIRTIO_PCI_QUEUE_PFN, (qphys / PAGE as u64) as u32);
    outb(
        IOBASE + VIRTIO_PCI_STATUS,
        VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_DRIVER_OK,
    );
    let lo = inl(IOBASE + 0x14);
    let hi = inl(IOBASE + 0x18);
    let mut sectors = ((hi as u64) << 32) | (lo as u64);
    if sectors == 0 {
        sectors = 2048;
    }
    VDEV.name = [0; 16];
    VDEV.name[0] = b'v';
    VDEV.name[1] = b'd';
    VDEV.name[2] = b'a';
    VDEV.sectors = sectors;
    VDEV.read = Some(vb_read);
    VDEV.write = Some(vb_write);
    VDEV.priv_data = core::ptr::null_mut();
    blk_register(&mut VDEV as *mut BlkDev);
    log_printf(
        b"[OK] virtio-blk initialized (%s sectors=%lu iobase=%x num=%u)\n\0".as_ptr(),
        VDEV.name.as_ptr(),
        sectors,
        IOBASE as u32,
        NUM as u32,
    );
}
