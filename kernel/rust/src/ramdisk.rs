// kernel/rust/src/ramdisk.rs: defines rd_read, rd_write, ramdisk_init.
use core::ffi::c_void;
use crate::blk::BlkDev;

extern "C" {
    fn kmalloc(size: usize) -> *mut u8;
    fn blk_register(dev: *mut BlkDev) -> i32;
}

static mut RD: BlkDev = BlkDev {
    name: [0; 16],
    sectors: 0,
    read: None,
    write: None,
    priv_data: core::ptr::null_mut(),
};
static mut DATA: *mut u8 = core::ptr::null_mut();

unsafe extern "C" fn rd_read(_d: *mut BlkDev, lba: u64, count: u32, buf: *mut c_void) -> i32 {
    if DATA.is_null() || buf.is_null() {
        return -1;
    }
    let dst = buf as *mut u8;
    for i in 0..count as usize {
        let src = DATA.add((lba as usize + i) * 512);
        core::ptr::copy_nonoverlapping(src, dst.add(i * 512), 512);
    }
    0
}

unsafe extern "C" fn rd_write(_d: *mut BlkDev, lba: u64, count: u32, buf: *const c_void) -> i32 {
    if DATA.is_null() || buf.is_null() {
        return -1;
    }
    let src = buf as *const u8;
    for i in 0..count as usize {
        let dst = DATA.add((lba as usize + i) * 512);
        core::ptr::copy_nonoverlapping(src.add(i * 512), dst, 512);
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn ramdisk_init() {
    let size = 1024 * 1024usize;
    DATA = kmalloc(size);
    if DATA.is_null() {
        return;
    }
    core::ptr::write_bytes(DATA, 0, size);
    RD.name = [0; 16];
    RD.name[0] = b'r';
    RD.name[1] = b'a';
    RD.name[2] = b'm';
    RD.name[3] = b'0';
    RD.sectors = (size / 512) as u64;
    RD.read = Some(rd_read);
    RD.write = Some(rd_write);
    RD.priv_data = core::ptr::null_mut();
    blk_register(&mut RD as *mut BlkDev);
}
