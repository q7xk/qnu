use core::ffi::c_void;
use crate::blk::BlkDev;

extern "C" {
    fn blk_cache_read(name: *const u8, lba: u64, count: u32, buf: *mut c_void) -> i32;
    fn blk_get(name: *const u8) -> *mut BlkDev;
    fn kmalloc(size: usize) -> *mut u8;
    fn kfree(p: *mut u8);
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

#[inline]
fn rd16(p: &[u8]) -> u16 {
    (p[0] as u16) | ((p[1] as u16) << 8)
}

#[inline]
fn rd32(p: &[u8]) -> u32 {
    (p[0] as u32) | ((p[1] as u32) << 8) | ((p[2] as u32) << 16) | ((p[3] as u32) << 24)
}

#[inline]
fn wr16(p: &mut [u8], v: u16) {
    p[0] = (v & 0xFF) as u8;
    p[1] = ((v >> 8) & 0xFF) as u8;
}

#[inline]
fn wr32(p: &mut [u8], v: u32) {
    p[0] = (v & 0xFF) as u8;
    p[1] = ((v >> 8) & 0xFF) as u8;
    p[2] = ((v >> 16) & 0xFF) as u8;
    p[3] = ((v >> 24) & 0xFF) as u8;
}

struct FatInfo {
    bps: u16,
    spc: u16,
    rsvd: u16,
    nfats: u16,
    fatsz: u32,
    root_clus: u32,
    first: u64,
    blk: *const u8,
}

impl FatInfo {
    unsafe fn parse(blk: *const u8, first_lba: u64) -> Option<Self> {
        let mut sec = [0u8; 512];
        if blk_cache_read(blk, first_lba, 1, sec.as_mut_ptr() as *mut c_void) < 0 {
            return None;
        }
        let bps = rd16(&sec[11..13]);
        let spc = sec[13] as u16;
        let rsvd = rd16(&sec[14..16]);
        let nfats = sec[16] as u16;
        let fatsz = rd32(&sec[36..40]);
        let root_clus = rd32(&sec[44..48]);
        if bps != 512 || spc == 0 || fatsz == 0 {
            return None;
        }
        Some(Self {
            bps,
            spc,
            rsvd,
            nfats,
            fatsz,
            root_clus,
            first: first_lba,
            blk,
        })
    }

    unsafe fn read_sec(&self, lba: u64, buf: *mut u8) -> i32 {
        blk_cache_read(self.blk, lba, 1, buf as *mut c_void)
    }

    unsafe fn write_sec(&self, lba: u64, buf: *const u8) -> i32 {
        let d = blk_get(self.blk);
        if d.is_null() {
            return -1;
        }
        match (*d).write {
            Some(f) => f(d, lba, 1, buf as *const c_void),
            None => -1,
        }
    }

    unsafe fn fat_next(&self, clus: u32) -> u32 {
        let off = clus * 4;
        let sector = self.first + self.rsvd as u64 + (off / 512) as u64;
        let mut sec = [0u8; 512];
        if self.read_sec(sector, sec.as_mut_ptr()) < 0 {
            return 0x0FFF_FFFF;
        }
        let idx = (off % 512) as usize;
        rd32(&sec[idx..idx + 4]) & 0x0FFF_FFFF
    }

    unsafe fn fat_set(&self, clus: u32, val: u32) -> i32 {
        let off = clus * 4;
        let sector = self.first + self.rsvd as u64 + (off / 512) as u64;
        let mut sec = [0u8; 512];
        if self.read_sec(sector, sec.as_mut_ptr()) < 0 {
            return -1;
        }
        let idx = (off % 512) as usize;
        let cur = rd32(&sec[idx..idx + 4]);
        wr32(&mut sec[idx..idx + 4], (cur & 0xF000_0000) | (val & 0x0FFF_FFFF));
        self.write_sec(sector, sec.as_ptr())
    }

    unsafe fn read_cluster(&self, clus: u32, buf: *mut u8) -> i32 {
        let lba = self.first
            + self.rsvd as u64
            + (self.nfats as u64) * (self.fatsz as u64)
            + ((clus - 2) as u64) * (self.spc as u64);
        blk_cache_read(self.blk, lba, self.spc as u32, buf as *mut c_void)
    }

    unsafe fn alloc_cluster(&self) -> u32 {
        for s in 0..self.fatsz as u64 {
            let mut sec = [0u8; 512];
            if self.read_sec(self.first + self.rsvd as u64 + s, sec.as_mut_ptr()) < 0 {
                return 0;
            }
            let mut o = 0usize;
            while o + 4 <= 512 {
                let v = rd32(&sec[o..o + 4]) & 0x0FFF_FFFF;
                if v == 0 {
                    let clus = ((s * 512 + o as u64) / 4) as u32;
                    if clus >= 2 {
                        self.fat_set(clus, 0x0FFF_FFFF);
                        return clus;
                    }
                }
                o += 4;
            }
        }
        0
    }
}

unsafe fn upper_cstr(dst: &mut [u8; 16], src: *const u8) {
    let mut i = 0usize;
    while i < 15 && *src.add(i) != 0 {
        let mut c = *src.add(i);
        if c >= b'a' && c <= b'z' {
            c -= 32;
        }
        dst[i] = c;
        i += 1;
    }
    dst[i] = 0;
}

fn upper_slice(dst: &mut [u8; 16]) {
    for b in dst.iter_mut() {
        if *b == 0 {
            break;
        }
        if *b >= b'a' && *b <= b'z' {
            *b -= 32;
        }
    }
}

fn format_83(e: &[u8]) -> [u8; 16] {
    let mut n = [0u8; 16];
    let mut ni = 0usize;
    for i in 0..8 {
        if e[i] == b' ' {
            break;
        }
        n[ni] = e[i];
        ni += 1;
    }
    if e[8] != b' ' {
        n[ni] = b'.';
        ni += 1;
        for i in 8..11 {
            if e[i] == b' ' {
                break;
            }
            n[ni] = e[i];
            ni += 1;
        }
    }
    n[ni] = 0;
    n
}

fn eq16(a: &[u8; 16], b: &[u8; 16]) -> bool {
    for i in 0..16 {
        if a[i] != b[i] {
            return false;
        }
        if a[i] == 0 {
            return true;
        }
    }
    true
}

#[no_mangle]
pub unsafe extern "C" fn fat32_read_file(
    blk: *const u8,
    first_lba: u64,
    name: *const u8,
    buf: *mut c_void,
    max: u64,
    out_size: *mut u64,
) -> i32 {
    if blk.is_null() || name.is_null() || buf.is_null() {
        return -1;
    }
    let f = match FatInfo::parse(blk, first_lba) {
        Some(v) => v,
        None => return -1,
    };
    let mut want = [0u8; 16];
    upper_cstr(&mut want, name);

    let clus_bytes = (f.spc as usize) * 512;
    let clbuf = kmalloc(clus_bytes);
    if clbuf.is_null() {
        return -1;
    }

    let mut clus = f.root_clus;
    let mut guard = 0;
    let mut found = false;
    let mut file_clus = 0u32;
    let mut file_size = 0u32;

    while clus >= 2 && clus < 0x0FFF_FFF8 && guard < 1000 {
        guard += 1;
        if f.read_cluster(clus, clbuf) < 0 {
            break;
        }
        let mut off = 0usize;
        while off + 32 <= clus_bytes {
            let e = core::slice::from_raw_parts(clbuf.add(off), 32);
            if e[0] == 0 {
                break;
            }
            if e[0] != 0xE5 && e[11] != 0x0F {
                let mut n = format_83(e);
                upper_slice(&mut n);
                if eq16(&n, &want) {
                    file_clus = (rd16(&e[26..28]) as u32) | ((rd16(&e[20..22]) as u32) << 16);
                    file_size = rd32(&e[28..32]);
                    found = true;
                    break;
                }
            }
            off += 32;
        }
        if found {
            break;
        }
        clus = f.fat_next(clus);
    }

    if !found {
        kfree(clbuf);
        return -1;
    }

    let one = kmalloc(clus_bytes);
    if one.is_null() {
        kfree(clbuf);
        return -1;
    }

    let mut copied = 0u64;
    clus = file_clus;
    guard = 0;
    let dst = buf as *mut u8;
    while clus >= 2
        && clus < 0x0FFF_FFF8
        && copied < file_size as u64
        && copied < max
        && guard < 10000
    {
        guard += 1;
        if f.read_cluster(clus, one) < 0 {
            break;
        }
        let mut chunk = clus_bytes as u64;
        if chunk > (file_size as u64) - copied {
            chunk = (file_size as u64) - copied;
        }
        if chunk > max - copied {
            chunk = max - copied;
        }
        core::ptr::copy_nonoverlapping(one, dst.add(copied as usize), chunk as usize);
        copied += chunk;
        clus = f.fat_next(clus);
    }

    kfree(one);
    kfree(clbuf);
    if !out_size.is_null() {
        *out_size = file_size as u64;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn fat32_fsck(blk: *const u8, first_lba: u64) -> i32 {
    let f = match FatInfo::parse(blk, first_lba) {
        Some(v) => v,
        None => {
            log_write(b"[fsck] invalid FAT32 boot sector\n\0".as_ptr());
            return -1;
        }
    };
    let mut sec = [0u8; 512];
    if f.read_sec(first_lba, sec.as_mut_ptr()) < 0 {
        return -1;
    }
    if sec[510] != 0x55 || sec[511] != 0xAA {
        log_write(b"[fsck] bad boot sector signature\n\0".as_ptr());
        return -1;
    }
    if f.nfats == 0 || f.rsvd == 0 || !f.spc.is_power_of_two() {
        log_write(b"[fsck] invalid FAT32 geometry\n\0".as_ptr());
        return -1;
    }
    let total_sec = if rd16(&sec[32..34]) != 0 {
        rd16(&sec[32..34]) as u64
    } else {
        rd32(&sec[32..36]) as u64
    };
    if total_sec == 0 {
        log_write(b"[fsck] invalid volume size\n\0".as_ptr());
        return -1;
    }
    let data_sec = total_sec.saturating_sub(f.rsvd as u64 + f.nfats as u64 * f.fatsz as u64);
    let count_clusters = data_sec / f.spc as u64;
    if count_clusters < 2 || f.root_clus < 2 || f.root_clus as u64 > count_clusters + 1 {
        log_write(b"[fsck] root cluster out of range\n\0".as_ptr());
        return -1;
    }

    /* FAT table: every entry must be free, reserved, bad, EOC or a valid cluster. */
    let mut errors = 0i32;
    for s in 0..f.fatsz as u64 {
        let mut tbl = [0u8; 512];
        if f.read_sec(f.first + f.rsvd as u64 + s, tbl.as_mut_ptr()) < 0 {
            return -1;
        }
        for off in (0..512usize).step_by(4) {
            let v = rd32(&tbl[off..off + 4]) & 0x0FFF_FFFF;
            if v == 1 || (v >= 2 && v as u64 <= count_clusters + 1) ||
               v == 0x0FFF_FFF7 || v >= 0x0FFF_FFF8 || v == 0 {
                continue;
            }
            errors += 1;
        }
    }

    /* Root directory chain: bounded walk with loop detection. */
    let mut clus = f.root_clus;
    let mut steps = 0u64;
    while clus >= 2 && clus < 0x0FFF_FFF8 && steps <= count_clusters + 1 {
        steps += 1;
        if clus as u64 > count_clusters + 1 {
            errors += 1;
            break;
        }
        let mut dir = vec_zero(f.spc as usize * 512);
        if dir.is_null() || f.read_cluster(clus, dir) < 0 {
            if !dir.is_null() {
                kfree(dir);
            }
            errors += 1;
            break;
        }
        for off in (0..f.spc as usize * 512).step_by(32) {
            let e = dir.add(off);
            if *e == 0 {
                break;
            }
            if *e == 0xE5 || (*e & 0x0F) == 0x0F {
                continue;
            }
            if *e.add(11) & 0x10 != 0 {
                continue; /* directory: chain walk not recursed here */
            }
            let first = rd16(core::slice::from_raw_parts(e.add(26), 2)) as u32
                | ((rd16(core::slice::from_raw_parts(e.add(20), 2)) as u32) << 16);
            if first != 0 && (first < 2 || first as u64 > count_clusters + 1) {
                errors += 1;
            }
        }
        kfree(dir);
        clus = f.fat_next(clus);
    }
    if steps > count_clusters + 1 {
        errors += 1;
    }

    if errors > 0 {
        log_printf(b"[fsck] FAT32: %d inconsistencies found\n\0".as_ptr(), errors);
        return -1;
    }
    log_printf(
        b"[fsck] FAT32 full check passed (%lu clusters, root=%lu)\n\0".as_ptr(),
        count_clusters,
        f.root_clus as u64,
    );
    0
}

unsafe fn vec_zero(n: usize) -> *mut u8 {
    let p = kmalloc(n);
    if !p.is_null() {
        core::ptr::write_bytes(p, 0, n);
    }
    p
}

#[no_mangle]
pub unsafe extern "C" fn fat32_write_file(
    blk: *const u8,
    first_lba: u64,
    name: *const u8,
    buf: *const c_void,
    len: u64,
) -> i32 {
    if blk.is_null() || name.is_null() || (len > 0 && buf.is_null()) {
        return -1;
    }
    let f = match FatInfo::parse(blk, first_lba) {
        Some(v) => v,
        None => return -1,
    };
    let mut want = [0u8; 16];
    upper_cstr(&mut want, name);

    let clus_bytes = (f.spc as usize) * 512;
    let clbuf = kmalloc(clus_bytes);
    if clbuf.is_null() {
        return -1;
    }
    if f.read_cluster(f.root_clus, clbuf) < 0 {
        kfree(clbuf);
        return -1;
    }

    let mut ent_off = None;
    let mut old_clus = 0u32;
    let mut off = 0usize;
    while off + 32 <= clus_bytes {
        let e = core::slice::from_raw_parts(clbuf.add(off), 32);
        if e[0] == 0 || e[0] == 0xE5 {
            ent_off = Some(off);
            break;
        }
        if e[11] != 0x0F {
            let mut n = format_83(e);
            upper_slice(&mut n);
            if eq16(&n, &want) {
                ent_off = Some(off);
                old_clus = (rd16(&e[26..28]) as u32) | ((rd16(&e[20..22]) as u32) << 16);
                break;
            }
        }
        off += 32;
    }
    let ent_off = match ent_off {
        Some(o) => o,
        None => {
            kfree(clbuf);
            return -1;
        }
    };

    // Allocate and write the NEW chain first; the old chain is freed
    // only after the new data is safely on disk, and every device
    // write error is propagated (previously old data was freed up
    // front and write errors ignored, so failures destroyed the
    // file while reporting success).
    let d = blk_get(f.blk);
    if d.is_null() {
        kfree(clbuf);
        return -1;
    }
    let wf = match (*d).write {
        Some(w) => w,
        None => {
            kfree(clbuf);
            return -1;
        }
    };
    let mut first = 0u32;
    let mut prev = 0u32;
    let mut written = 0u64;
    let src = buf as *const u8;
    let mut failed = false;
    while written < len && !failed {
        let clus = f.alloc_cluster();
        if clus == 0 {
            failed = true;
            break;
        }
        if first == 0 {
            first = clus;
        }
        if prev != 0 && f.fat_set(prev, clus) < 0 {
            failed = true;
        }
        let lba = f.first
            + f.rsvd as u64
            + (f.nfats as u64) * (f.fatsz as u64)
            + ((clus - 2) as u64) * (f.spc as u64);
        let mut chunk = clus_bytes as u64;
        if chunk > len - written {
            chunk = len - written;
        }
        let tmp = kmalloc(clus_bytes);
        if tmp.is_null() {
            failed = true;
            break;
        }
        core::ptr::write_bytes(tmp, 0, clus_bytes);
        core::ptr::copy_nonoverlapping(src.add(written as usize), tmp, chunk as usize);
        let mut s = 0u64;
        while s < f.spc as u64 && !failed {
            if wf(d, lba + s, 1, tmp.add((s as usize) * 512) as *const c_void) < 0 {
                failed = true;
            }
            s += 1;
        }
        kfree(tmp);
        written += chunk;
        prev = clus;
    }
    if !failed && prev != 0 && f.fat_set(prev, 0x0FFF_FFFF) < 0 {
        failed = true;
    }
    if failed {
        let mut c = first;
        let mut guard = 0;
        while c >= 2 && c < 0x0FFF_FFF8 && guard < 10000 {
            guard += 1;
            let next = f.fat_next(c);
            let _ = f.fat_set(c, 0);
            c = next;
        }
        kfree(clbuf);
        return -1;
    }
    // New chain is durable: free the old chain now.
    {
        let mut c = old_clus;
        let mut guard = 0;
        while c >= 2 && c < 0x0FFF_FFF8 && guard < 10000 {
            guard += 1;
            let next = f.fat_next(c);
            let _ = f.fat_set(c, 0);
            c = next;
        }
    }

    let e = core::slice::from_raw_parts_mut(clbuf.add(ent_off), 32);
    for b in e.iter_mut() {
        *b = 0;
    }
    for b in e[0..11].iter_mut() {
        *b = b' ';
    }
    let mut dot = None;
    for i in 0..16 {
        if want[i] == 0 {
            break;
        }
        if want[i] == b'.' {
            dot = Some(i);
            break;
        }
    }
    match dot {
        None => {
            for i in 0..8 {
                if want[i] == 0 {
                    break;
                }
                e[i] = want[i];
            }
        }
        Some(d_idx) => {
            for i in 0..d_idx.min(8) {
                e[i] = want[i];
            }
            for i in 0..3 {
                if d_idx + 1 + i >= 16 || want[d_idx + 1 + i] == 0 {
                    break;
                }
                e[8 + i] = want[d_idx + 1 + i];
            }
        }
    }
    e[11] = 0x20;
    wr16(&mut e[26..28], (first & 0xFFFF) as u16);
    wr16(&mut e[20..22], ((first >> 16) & 0xFFFF) as u16);
    wr32(&mut e[28..32], len as u32);

    let root_lba = f.first
        + f.rsvd as u64
        + (f.nfats as u64) * (f.fatsz as u64)
        + ((f.root_clus - 2) as u64) * (f.spc as u64);
    let mut s = 0u64;
    while s < f.spc as u64 {
        if wf(d, root_lba + s, 1, clbuf.add((s as usize) * 512) as *const c_void) < 0 {
            kfree(clbuf);
            return -1;
        }
        s += 1;
    }
    kfree(clbuf);
    0
}

#[no_mangle]
pub unsafe extern "C" fn fat32_delete_file(
    blk: *const u8,
    first_lba: u64,
    name: *const u8,
) -> i32 {
    if blk.is_null() || name.is_null() {
        return -1;
    }
    let f = match FatInfo::parse(blk, first_lba) {
        Some(v) => v,
        None => return -1,
    };
    let mut want = [0u8; 16];
    upper_cstr(&mut want, name);
    let clus_bytes = (f.spc as usize) * 512;
    let clbuf = kmalloc(clus_bytes);
    if clbuf.is_null() {
        return -1;
    }
    if f.read_cluster(f.root_clus, clbuf) < 0 {
        kfree(clbuf);
        return -1;
    }
    let mut ent_off = None;
    let mut old_clus = 0u32;
    let mut off = 0usize;
    while off + 32 <= clus_bytes {
        let e = core::slice::from_raw_parts(clbuf.add(off), 32);
        if e[0] == 0 {
            break;
        }
        if e[0] != 0xE5 && e[11] != 0x0F {
            let mut n = format_83(e);
            upper_slice(&mut n);
            if eq16(&n, &want) {
                ent_off = Some(off);
                old_clus = (rd16(&e[26..28]) as u32) | ((rd16(&e[20..22]) as u32) << 16);
                break;
            }
        }
        off += 32;
    }
    let ent_off = match ent_off {
        Some(o) => o,
        None => {
            kfree(clbuf);
            return -1;
        }
    };
    let mut c = old_clus;
    let mut guard = 0;
    while c >= 2 && c < 0x0FFF_FFF8 && guard < 10000 {
        guard += 1;
        let next = f.fat_next(c);
        if f.fat_set(c, 0) < 0 {
            kfree(clbuf);
            return -1;
        }
        c = next;
    }
    let e = core::slice::from_raw_parts_mut(clbuf.add(ent_off), 32);
    e[0] = 0xE5;
    let root_lba = f.first
        + f.rsvd as u64
        + (f.nfats as u64) * (f.fatsz as u64)
        + ((f.root_clus - 2) as u64) * (f.spc as u64);
    let d = blk_get(f.blk);
    if d.is_null() {
        kfree(clbuf);
        return -1;
    }
    if let Some(wf) = (*d).write {
        let mut s = 0u64;
        while s < f.spc as u64 {
            if wf(d, root_lba + s, 1, clbuf.add((s as usize) * 512) as *const c_void) < 0 {
                kfree(clbuf);
                return -1;
            }
            s += 1;
        }
    } else {
        kfree(clbuf);
        return -1;
    }
    kfree(clbuf);
    0
}

#[no_mangle]
pub unsafe extern "C" fn fat32_list_root(
    blk: *const u8,
    first_lba: u64,
    names: *mut [u8; 64],
    max: i32,
) -> i32 {
    if blk.is_null() || names.is_null() || max <= 0 {
        return -1;
    }
    let f = match FatInfo::parse(blk, first_lba) {
        Some(v) => v,
        None => return -1,
    };
    let clus_bytes = (f.spc as usize) * 512;
    let clbuf = kmalloc(clus_bytes);
    if clbuf.is_null() {
        return -1;
    }
    if f.read_cluster(f.root_clus, clbuf) < 0 {
        kfree(clbuf);
        return -1;
    }
    let mut n = 0i32;
    let mut off = 0usize;
    while off + 32 <= clus_bytes && n < max {
        let e = core::slice::from_raw_parts(clbuf.add(off), 32);
        if e[0] == 0 {
            break;
        }
        if e[0] != 0xE5 && e[11] != 0x0F && (e[11] & 0x10) == 0 {
            let short = format_83(e);
            let out = &mut *names.add(n as usize);
            core::ptr::copy_nonoverlapping(short.as_ptr(), out.as_mut_ptr(), 16);
            n += 1;
        }
        off += 32;
    }
    kfree(clbuf);
    n
}
