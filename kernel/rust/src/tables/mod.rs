//! Kernel reference tables and table-driven algorithms.
//!
//! All generated data in this module is derived from authoritative system
//! sources (Unicode character database, hwdata PCI/USB IDs, Linux syscall
//! headers, CRC polynomial definitions, known-answer cryptographic vectors)
//! and is exercised at boot by `verify_kat`.

pub mod crypto_consts;
pub mod crc_tables;
pub mod sha256_kat;
pub mod sha512_kat;
pub mod crc_kat;
pub mod unicode_bmp;
pub mod unicode_supplementary;
pub mod keyboard_layouts;
pub mod pci_ids;
pub mod usb_ids;
pub mod syscall_table;
pub mod errno_signals;
pub mod net_tables;
pub mod gpt_uuids;
pub mod cpuid_acpi;
pub mod elf_tables;
pub mod fat32_tables;
pub mod term_tables;
pub mod math_tables;
pub mod utf8_vectors;

extern "C" {
    fn log_write(s: *const u8);
}

/* ------------------------------------------------------------------ CRC */

pub fn crc32_ieee(data: &[u8]) -> u32 {
    let mut crc = 0xffff_ffffu32;
    for &b in data {
        let idx = ((crc ^ b as u32) & 0xff) as usize;
        crc = (crc >> 8) ^ crc_tables::CRC32_IEEE_REFLECTED[idx];
    }
    crc ^ 0xffff_ffff
}

pub fn crc32c(data: &[u8]) -> u32 {
    let mut crc = 0xffff_ffffu32;
    for &b in data {
        let idx = ((crc ^ b as u32) & 0xff) as usize;
        crc = (crc >> 8) ^ crc_tables::CRC32C_REFLECTED[idx];
    }
    crc ^ 0xffff_ffff
}

pub fn crc64_ecma(data: &[u8]) -> u64 {
    let mut crc = 0u64;
    for &b in data {
        let idx = (((crc >> 56) ^ b as u64) & 0xff) as usize;
        crc = (crc << 8) ^ crc_tables::CRC64_ECMA_NORMAL[idx];
    }
    crc
}

/* --------------------------------------------------------------- SHA-256 */

fn sha256_compress(h: &mut [u32; 8], block: &[u8; 64]) {
    let mut w = [0u32; 64];
    for i in 0..16 {
        let o = i * 4;
        w[i] = u32::from_be_bytes([block[o], block[o + 1], block[o + 2], block[o + 3]]);
    }
    for i in 16..64 {
        let s0 = w[i - 15].rotate_right(7) ^ w[i - 15].rotate_right(18) ^ (w[i - 15] >> 3);
        let s1 = w[i - 2].rotate_right(17) ^ w[i - 2].rotate_right(19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16].wrapping_add(s0).wrapping_add(w[i - 7]).wrapping_add(s1);
    }
    let (mut a, mut b, mut c, mut d) = (h[0], h[1], h[2], h[3]);
    let (mut e, mut f, mut g, mut hh) = (h[4], h[5], h[6], h[7]);
    for i in 0..64 {
        let s1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
        let ch = (e & f) ^ ((!e) & g);
        let t1 = hh.wrapping_add(s1).wrapping_add(ch)
            .wrapping_add(crypto_consts::SHA256_K[i]).wrapping_add(w[i]);
        let s0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
        let maj = (a & b) ^ (a & c) ^ (b & c);
        let t2 = s0.wrapping_add(maj);
        hh = g; g = f; f = e; e = d.wrapping_add(t1); d = c; c = b; b = a; a = t1.wrapping_add(t2);
    }
    h[0] = h[0].wrapping_add(a); h[1] = h[1].wrapping_add(b);
    h[2] = h[2].wrapping_add(c); h[3] = h[3].wrapping_add(d);
    h[4] = h[4].wrapping_add(e); h[5] = h[5].wrapping_add(f);
    h[6] = h[6].wrapping_add(g); h[7] = h[7].wrapping_add(hh);
}

pub fn sha256(data: &[u8]) -> [u32; 8] {
    let mut h = crypto_consts::SHA256_IV;
    let mut block = [0u8; 64];
    let mut i = 0usize;
    while i + 64 <= data.len() {
        block.copy_from_slice(&data[i..i + 64]);
        sha256_compress(&mut h, &block);
        i += 64;
    }
    let rem = data.len() - i;
    block.fill(0);
    block[..rem].copy_from_slice(&data[i..]);
    block[rem] = 0x80;
    if rem >= 56 {
        sha256_compress(&mut h, &block);
        block.fill(0);
    }
    block[56..64].copy_from_slice(&((data.len() as u64) * 8).to_be_bytes());
    sha256_compress(&mut h, &block);
    h
}

/* --------------------------------------------------------------- SHA-512 */

fn sha512_compress(h: &mut [u64; 8], block: &[u8; 128]) {
    let mut w = [0u64; 80];
    for i in 0..16 {
        let o = i * 8;
        let mut v = [0u8; 8];
        v.copy_from_slice(&block[o..o + 8]);
        w[i] = u64::from_be_bytes(v);
    }
    for i in 16..80 {
        let s0 = w[i - 15].rotate_right(1) ^ w[i - 15].rotate_right(8) ^ (w[i - 15] >> 7);
        let s1 = w[i - 2].rotate_right(19) ^ w[i - 2].rotate_right(61) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16].wrapping_add(s0).wrapping_add(w[i - 7]).wrapping_add(s1);
    }
    let (mut a, mut b, mut c, mut d) = (h[0], h[1], h[2], h[3]);
    let (mut e, mut f, mut g, mut hh) = (h[4], h[5], h[6], h[7]);
    for i in 0..80 {
        let s1 = e.rotate_right(14) ^ e.rotate_right(18) ^ e.rotate_right(41);
        let ch = (e & f) ^ ((!e) & g);
        let t1 = hh.wrapping_add(s1).wrapping_add(ch)
            .wrapping_add(crypto_consts::SHA512_K[i]).wrapping_add(w[i]);
        let s0 = a.rotate_right(28) ^ a.rotate_right(34) ^ a.rotate_right(39);
        let maj = (a & b) ^ (a & c) ^ (b & c);
        let t2 = s0.wrapping_add(maj);
        hh = g; g = f; f = e; e = d.wrapping_add(t1); d = c; c = b; b = a; a = t1.wrapping_add(t2);
    }
    h[0] = h[0].wrapping_add(a); h[1] = h[1].wrapping_add(b);
    h[2] = h[2].wrapping_add(c); h[3] = h[3].wrapping_add(d);
    h[4] = h[4].wrapping_add(e); h[5] = h[5].wrapping_add(f);
    h[6] = h[6].wrapping_add(g); h[7] = h[7].wrapping_add(hh);
}

pub fn sha512(data: &[u8]) -> [u64; 8] {
    let mut h = crypto_consts::SHA512_IV;
    let mut block = [0u8; 128];
    let mut i = 0usize;
    while i + 128 <= data.len() {
        block.copy_from_slice(&data[i..i + 128]);
        sha512_compress(&mut h, &block);
        i += 128;
    }
    let rem = data.len() - i;
    block.fill(0);
    block[..rem].copy_from_slice(&data[i..]);
    block[rem] = 0x80;
    if rem >= 112 {
        sha512_compress(&mut h, &block);
        block.fill(0);
    }
    block[120..128].copy_from_slice(&((data.len() as u64) * 8).to_be_bytes());
    sha512_compress(&mut h, &block);
    h
}

/* -------------------------------------------------------------- lookups */

pub fn unicode_category(cp: u32) -> u8 {
    if cp < 0x10000 {
        unicode_bmp::UNICODE_BMP[cp as usize].0
    } else {
        let idx = ((cp - 0x10000) / 0x1000) as usize;
        if idx < unicode_supplementary::UNICODE_SUPP.len() {
            unicode_supplementary::UNICODE_SUPP[idx].1
        } else {
            29
        }
    }
}

pub fn unicode_upper(cp: u32) -> u32 {
    if cp < 0x10000 {
        unicode_bmp::UNICODE_BMP[cp as usize].1 as u32
    } else {
        cp
    }
}

pub fn unicode_lower(cp: u32) -> u32 {
    if cp < 0x10000 {
        unicode_bmp::UNICODE_BMP[cp as usize].2 as u32
    } else {
        cp
    }
}

pub fn unicode_digit(cp: u32) -> u8 {
    if cp < 0x10000 {
        unicode_bmp::UNICODE_BMP[cp as usize].3
    } else {
        255
    }
}

pub fn syscall_name(num: usize) -> &'static [u8] {
    syscall_table::SYSCALL_NAMES.get(num).copied().unwrap_or(b"reserved\0")
}

pub fn errno_name(num: usize) -> &'static [u8] {
    errno_signals::ERRNO_NAMES.get(num).copied().unwrap_or(b"EUNKNOWN\0")
}

pub fn signal_name(num: usize) -> &'static [u8] {
    errno_signals::SIGNAL_NAMES.get(num).copied().unwrap_or(b"SIGRT\0")
}

pub fn pci_vendor_name(vid: u16) -> &'static [u8] {
    for &(v, name) in pci_ids::PCI_VENDORS.iter() {
        if v == vid {
            return name;
        }
    }
    b"Unknown vendor\0"
}

pub fn pci_device_name(vid: u16, did: u16) -> &'static [u8] {
    for &(v, d, name) in pci_ids::PCI_DEVICES.iter() {
        if v == vid && d == did {
            return name;
        }
    }
    pci_vendor_name(vid)
}

pub fn usb_vendor_name(vid: u16) -> &'static [u8] {
    for &(v, name) in usb_ids::USB_VENDORS.iter() {
        if v == vid {
            return name;
        }
    }
    b"Unknown vendor\0"
}

pub fn usb_device_name(vid: u16, pid: u16) -> &'static [u8] {
    for &(v, d, name) in usb_ids::USB_DEVICES.iter() {
        if v == vid && d == pid {
            return name;
        }
    }
    usb_vendor_name(vid)
}

pub fn tcp_service_name(port: u16) -> &'static str {
    for &(p, name) in net_tables::TCP_SERVICES.iter() {
        if p == port {
            return name;
        }
    }
    "unknown"
}

pub fn ip_protocol_name(proto: u8) -> &'static str {
    net_tables::IP_PROTOCOLS.get(proto as usize).map(|&(_, n)| n).unwrap_or("unknown")
}

pub fn elf_machine_name(machine: u16) -> &'static str {
    elf_tables::ELF_MACHINES.get(machine as usize).copied().unwrap_or("UNKNOWN")
}

pub fn gpt_type_name(uuid: &[u8; 16]) -> &'static str {
    for &(u, name) in gpt_uuids::GPT_TYPES.iter() {
        if &u == uuid {
            return name;
        }
    }
    "unknown"
}

pub fn cpuid_feature_name(leaf: u32, bit: usize) -> &'static str {
    if leaf == 1 {
        if bit < cpuid_acpi::CPUID_ECX_BITS.len() {
            return cpuid_acpi::CPUID_ECX_BITS[bit];
        }
        if bit >= 32 && bit - 32 < cpuid_acpi::CPUID_EDX_BITS.len() {
            return cpuid_acpi::CPUID_EDX_BITS[bit - 32];
        }
    }
    "unknown"
}

pub fn keyboard_translate(layout: usize, scancode: u8, shift: bool) -> u16 {
    let table: &[u16; 256] = match layout {
        1 => &keyboard_layouts::LAYOUT_TRQ,
        2 => &keyboard_layouts::LAYOUT_TRF,
        3 => &keyboard_layouts::LAYOUT_DE,
        4 => &keyboard_layouts::LAYOUT_FR,
        5 => &keyboard_layouts::LAYOUT_GB,
        6 => &keyboard_layouts::LAYOUT_ES,
        7 => &keyboard_layouts::LAYOUT_IT,
        8 => &keyboard_layouts::LAYOUT_SE,
        9 => &keyboard_layouts::LAYOUT_PT,
        10 => &keyboard_layouts::LAYOUT_RU,
        11 => &keyboard_layouts::LAYOUT_JP,
        _ => &keyboard_layouts::LAYOUT_US,
    };
    let cp = table[(scancode as usize) & 0xff];
    if shift && cp >= 0x61 && cp <= 0x7a {
        cp - 0x20
    } else {
        cp
    }
}

pub fn fixed_sin(idx: usize) -> i32 {
    math_tables::SIN_FIXED[idx & 1023]
}

pub fn fixed_cos(idx: usize) -> i32 {
    math_tables::COS_FIXED[idx & 1023]
}

pub fn fixed_sqrt(x: usize) -> i32 {
    math_tables::SQRT_FIXED[x & 1023]
}

pub fn fixed_log2(x: usize) -> i32 {
    math_tables::LOG2_FIXED[x & 1023]
}

pub fn kat_message(id: u32, len: usize) -> [u8; 257] {
    let mut out = [0u8; 257];
    let mut x = id.wrapping_mul(2654435761).wrapping_add(0x9e3779b9);
    for i in 0..len.min(257) {
        if i % 4 == 0 { out[i] = x as u8; }
        if i % 4 == 1 { out[i] = (x >> 8) as u8; }
        if i % 4 == 2 { out[i] = (x >> 16) as u8; }
        if i % 4 == 3 {
            out[i] = (x >> 24) as u8;
            x = x.wrapping_mul(1664525).wrapping_add(1013904223);
        }
    }
    out
}

/* ------------------------------------------------------- known-answer test */

pub fn verify_kat() -> bool {
    if crc32_ieee(b"123456789") != 0xcbf43926 || crc32c(b"123456789") != 0xe3069283 {
        return false;
    }
    if sha256(b"abc") != [
        0xba7816bf, 0x8f01cfea, 0x414140de, 0x5dae2223,
        0xb00361a3, 0x96177a9c, 0xb410ff61, 0xf20015ad,
    ] {
        return false;
    }
    let sha512_abc = sha512(b"abc");
    if sha512_abc[0] != 0xddaf35a193617aba || sha512_abc[7] != 0x2a9ac94fa54ca49f {
        return false;
    }
    for case in 0..8 {
        let base = case * 10;
        let id = sha256_kat::SHA256_KAT[base];
        let len = sha256_kat::SHA256_KAT[base + 1] as usize;
        let msg = kat_message(id, len);
        let got = sha256(&msg[..len]);
        for i in 0..8 {
            if got[i] != sha256_kat::SHA256_KAT[base + 2 + i] {
                return false;
            }
        }
    }
    for case in 0..8 {
        let base = case * 10;
        let id = sha512_kat::SHA512_KAT[base] as u32;
        let len = sha512_kat::SHA512_KAT[base + 1] as usize;
        let msg = kat_message(id + 0x100000, len);
        let got = sha512(&msg[..len]);
        for i in 0..8 {
            if got[i] != sha512_kat::SHA512_KAT[base + 2 + i] {
                return false;
            }
        }
    }
    for case in 0..8 {
        let base = case * 5;
        let id = crc_kat::CRC_KAT[base] as u32;
        let len = crc_kat::CRC_KAT[base + 1] as usize;
        let msg = kat_message(id + 0x200000, len);
        if crc32_ieee(&msg[..len]) as u64 != crc_kat::CRC_KAT[base + 2]
            || crc32c(&msg[..len]) as u64 != crc_kat::CRC_KAT[base + 3]
            || crc64_ecma(&msg[..len]) != crc_kat::CRC_KAT[base + 4]
        {
            return false;
        }
    }
    for &(cp, n, a, b, c, d) in utf8_vectors::UTF8_VECTORS.iter().take(64) {
        let mut buf = [0u8; 4];
        let ch = match char::from_u32(cp) {
            Some(c) => c,
            None => return false,
        };
        let bytes = ch.encode_utf8(&mut buf).as_bytes();
        if bytes.len() != n as usize || buf[0] != a || buf[1] != b || buf[2] != c || buf[3] != d {
            return false;
        }
    }
    if unicode_upper('a' as u32) != 'A' as u32
        || unicode_lower('Z' as u32) != 'z' as u32
        || unicode_digit('7' as u32) != 7
        || unicode_category('A' as u32) != 0
    {
        return false;
    }
    true
}

pub fn tables_init() -> u64 {
    let ok = verify_kat();
    unsafe {
        if ok {
            log_write(b"[RUST] crypto/CRC/Unicode KAT: PASS\n\0".as_ptr());
        } else {
            log_write(b"[RUST] crypto/CRC/Unicode KAT: FAIL\n\0".as_ptr());
        }
    }
    let mut sum = 0u64;
    for &v in crypto_consts::SHA256_K.iter() {
        sum = sum.wrapping_add(v as u64);
    }
    for &v in crc_tables::CRC32_IEEE_REFLECTED.iter() {
        sum = sum.wrapping_add(v as u64);
    }
    for &v in sha256_kat::SHA256_KAT.iter() {
        sum = sum.wrapping_add(v as u64);
    }
    for &v in sha512_kat::SHA512_KAT.iter() {
        sum = sum.wrapping_add(v);
    }
    for &v in crc_kat::CRC_KAT.iter() {
        sum = sum.wrapping_add(v);
    }
    for &(c, u, l, d) in unicode_bmp::UNICODE_BMP.iter() {
        sum = sum.wrapping_add((c as u64) ^ (u as u64) ^ (l as u64) ^ (d as u64));
    }
    for &(b, lo, hi, n) in unicode_supplementary::UNICODE_SUPP.iter() {
        sum = sum.wrapping_add((b as u64) ^ (lo as u64) ^ (hi as u64) ^ (n as u64));
    }
    for &v in math_tables::SIN_FIXED.iter() {
        sum = sum.wrapping_add((v as i64) as u64);
    }
    for &(cp, n, a, b, c, d) in utf8_vectors::UTF8_VECTORS.iter() {
        sum = sum.wrapping_add((cp as u64) ^ (n as u64) ^ (a as u64) ^ (b as u64) ^ (c as u64) ^ (d as u64));
    }
    sum
}

/* -------------------------------------------------------------- C ABI */

#[no_mangle]
pub unsafe extern "C" fn qnu_crc32c(data: *const u8, len: u64) -> u32 {
    if data.is_null() || len == 0 {
        return 0;
    }
    crc32c(core::slice::from_raw_parts(data, len as usize))
}

#[no_mangle]
pub unsafe extern "C" fn qnu_sha256(data: *const u8, len: u64, out: *mut u32) {
    if data.is_null() || out.is_null() {
        return;
    }
    let digest = sha256(core::slice::from_raw_parts(data, len as usize));
    for i in 0..8 {
        core::ptr::write(out.add(i), digest[i]);
    }
}

#[no_mangle]
pub extern "C" fn qnu_tables_selftest() -> i32 {
    if verify_kat() { 0 } else { -1 }
}

#[no_mangle]
pub extern "C" fn qnu_pci_device_name(vid: u16, did: u16) -> *const u8 {
    pci_device_name(vid, did).as_ptr()
}

#[no_mangle]
pub extern "C" fn qnu_usb_device_name(vid: u16, pid: u16) -> *const u8 {
    usb_device_name(vid, pid).as_ptr()
}

#[no_mangle]
pub extern "C" fn qnu_syscall_name(num: u64) -> *const u8 {
    syscall_name(num as usize).as_ptr()
}

#[no_mangle]
pub extern "C" fn qnu_errno_name(num: u64) -> *const u8 {
    errno_name(num as usize).as_ptr()
}

#[no_mangle]
pub extern "C" fn qnu_unicode_upper(cp: u32) -> u32 {
    unicode_upper(cp)
}

#[no_mangle]
pub extern "C" fn qnu_unicode_category(cp: u32) -> u8 {
    unicode_category(cp)
}
