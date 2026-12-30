//! Linux 1.0 fs/ext2/* equivalent: ext2 superblock probe & metadata parser.
pub const EXT2_MAGIC: u16 = 0xEF53;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct Ext2Info {
    pub valid: bool,
    pub inodes_count: u32,
    pub blocks_count: u32,
    pub free_blocks_count: u32,
    pub free_inodes_count: u32,
    pub block_size: u32,
    pub magic: u16,
}

#[no_mangle]
pub unsafe extern "C" fn ext2_probe_superblock(sb: *const u8, len: usize, out: *mut Ext2Info) -> i32 {
    if sb.is_null() || len < 64 {
        return -22;
    }
    let magic = u16::from_le_bytes([*sb.add(56), *sb.add(57)]);
    if magic != EXT2_MAGIC {
        return -1;
    }
    if !out.is_null() {
        let log_bs = u32::from_le_bytes([*sb.add(24), *sb.add(25), *sb.add(26), *sb.add(27)]);
        *out = Ext2Info {
            valid: true,
            inodes_count: u32::from_le_bytes([*sb.add(0), *sb.add(1), *sb.add(2), *sb.add(3)]),
            blocks_count: u32::from_le_bytes([*sb.add(4), *sb.add(5), *sb.add(6), *sb.add(7)]),
            free_blocks_count: u32::from_le_bytes([*sb.add(12), *sb.add(13), *sb.add(14), *sb.add(15)]),
            free_inodes_count: u32::from_le_bytes([*sb.add(16), *sb.add(17), *sb.add(18), *sb.add(19)]),
            block_size: 1024u32.wrapping_shl(log_bs),
            magic,
        };
    }
    0
}
