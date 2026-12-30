//! Linux 1.0 fs/minix/* equivalent: Minix FS superblock probe.
pub const MINIX_SUPER_MAGIC: u16 = 0x137F;
pub const MINIX_SUPER_MAGIC2: u16 = 0x138F;
pub const MINIX2_SUPER_MAGIC: u16 = 0x2468;

#[no_mangle]
pub unsafe extern "C" fn minixfs_probe(sb: *const u8, len: usize) -> i32 {
    if sb.is_null() || len < 20 {
        return -22;
    }
    let magic = u16::from_le_bytes([*sb.add(16), *sb.add(17)]);
    if magic == MINIX_SUPER_MAGIC || magic == MINIX_SUPER_MAGIC2 || magic == MINIX2_SUPER_MAGIC {
        0
    } else {
        -1
    }
}
