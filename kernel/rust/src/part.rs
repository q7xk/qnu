// kernel/rust/src/part.rs: defines part_scan_mbr, part_scan_gpt.
use core::ffi::c_void;

#[repr(C)]
pub struct Partition {
    pub first_lba: u64,
    pub sectors: u64,
    pub part_type: u32,
    pub gpt: bool,
}

extern "C" {
    fn blk_read(name: *const u8, lba: u64, count: u32, buf: *mut c_void) -> i32;
    fn log_printf(fmt: *const u8, ...);
}

#[inline]
fn rd32(p: &[u8]) -> u32 {
    (p[0] as u32) | ((p[1] as u32) << 8) | ((p[2] as u32) << 16) | ((p[3] as u32) << 24)
}

#[inline]
fn rd64(p: &[u8]) -> u64 {
    (rd32(&p[0..4]) as u64) | ((rd32(&p[4..8]) as u64) << 32)
}

#[no_mangle]
pub unsafe extern "C" fn part_scan_mbr(blk: *const u8, parts: *mut Partition, max: i32) -> i32 {
    if blk.is_null() || parts.is_null() || max <= 0 {
        return -1;
    }
    let mut sec = [0u8; 512];
    if blk_read(blk, 0, 1, sec.as_mut_ptr() as *mut c_void) < 0 {
        return -1;
    }
    if sec[510] != 0x55 || sec[511] != 0xAA {
        return -1;
    }
    let mut n = 0i32;
    for i in 0..4usize {
        if n >= max {
            break;
        }
        let off = 446 + i * 16;
        let e = &sec[off..off + 16];
        if e[4] == 0 {
            continue;
        }
        let p = &mut *parts.add(n as usize);
        p.part_type = e[4] as u32;
        p.first_lba = rd32(&e[8..12]) as u64;
        p.sectors = rd32(&e[12..16]) as u64;
        p.gpt = false;
        n += 1;
    }
    log_printf(b"[part] MBR entries=%d\n\0".as_ptr(), n);
    n
}

#[no_mangle]
pub unsafe extern "C" fn part_scan_gpt(blk: *const u8, parts: *mut Partition, max: i32) -> i32 {
    if blk.is_null() || parts.is_null() || max <= 0 {
        return -1;
    }
    let mut hdr = [0u8; 512];
    if blk_read(blk, 1, 1, hdr.as_mut_ptr() as *mut c_void) < 0 {
        return -1;
    }
    if &hdr[0..8] != b"EFI PART" {
        return -1;
    }
    let ent_lba = rd64(&hdr[72..80]);
    let num = rd32(&hdr[80..84]);
    let entsz = rd32(&hdr[84..88]);
    let mut n = 0i32;
    for i in 0..num {
        if n >= max {
            break;
        }
        let mut ent = [0u8; 512];
        let byte_off = (i as u64).saturating_mul(entsz as u64);
        let off = ent_lba + (byte_off / 512);
        let within = (byte_off % 512) as usize;
        if within + 48 > 512 {
            break;
        }
        if blk_read(blk, off, 1, ent.as_mut_ptr() as *mut c_void) < 0 {
            break;
        }
        let e = &ent[within..];
        let mut used = false;
        for k in 0..16 {
            if e[k] != 0 {
                used = true;
                break;
            }
        }
        if !used {
            continue;
        }
        let first = rd64(&e[32..40]);
        let last = rd64(&e[40..48]);
        if last < first {
            continue;
        }
        let p = &mut *parts.add(n as usize);
        p.first_lba = first;
        p.sectors = last + 1 - first;
        p.part_type = 1;
        p.gpt = true;
        n += 1;
    }
    log_printf(b"[part] GPT entries=%d\n\0".as_ptr(), n);
    n
}
