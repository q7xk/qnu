// kernel/zig/src/qnufs.zig: QNUFS Zig checksum/extent/txg primitives (qnufs_z_crc32, qnufs_z_extent_checksum, qnufs_z_txg_begin).
const std = @import("std");

pub const BLOCK_SIZE: u32 = 4096;
pub const MAX_EXTENTS = 16;
pub const MAX_SNAPSHOTS: usize = 32;
pub const FS_MAGIC: u32 = 0x514E5546; // "QNUF"

pub const QnufsExtent = extern struct {
    phys: u64 = 0,
    len: u32 = 0,
    checksum: u32 = 0,
    refcount: u16 = 0,
    flags: u16 = 0,
};

pub const QnufsInode = extern struct {
    id: u64 = 0,
    size: u64 = 0,
    mode: u32 = 0,
    flags: u32 = 0,
    n_extents: u16 = 0,
    generation: u32 = 0,
    checksum: u32 = 0,
    extents: [MAX_EXTENTS]QnufsExtent = std.mem.zeroes([MAX_EXTENTS]QnufsExtent),
};

pub const QnufsTxg = extern struct {
    txg: u64 = 0,
    synced_txg: u64 = 0,
    journal_entries: u32 = 0,
};

var global_txg: QnufsTxg = .{};

pub export fn qnufs_z_crc32(data: [*]const u8, len: usize) callconv(.c) u32 {
    var crc: u32 = 0xFFFF_FFFF;
    var i: usize = 0;
    while (i < len) : (i += 1) {
        crc ^= data[i];
        var j: u8 = 0;
        while (j < 8) : (j += 1) {
            const mask: u32 = if ((crc & 1) != 0) 0xFFFFFFFF else 0;
            crc = (crc >> 1) ^ (0xEDB88320 & mask);
        }
    }
    return ~crc;
}

pub export fn qnufs_z_extent_checksum(data: [*]const u8, len: usize) callconv(.c) u32 {
    // Fletcher-like mix over CRC32 for extent-level verification (ZFS-inspired checksum envelope).
    const c = qnufs_z_crc32(data, len);
    var mix: u32 = 2166136261;
    var i: usize = 0;
    while (i < len) : (i += 64) {
        mix ^= data[i];
        mix *%= 16777619;
    }
    return c ^ (mix << 1);
}

pub export fn qnufs_z_txg_begin() callconv(.c) u64 {
    global_txg.txg +%= 1;
    global_txg.journal_entries = 0;
    return global_txg.txg;
}

pub export fn qnufs_z_txg_commit(entry_count: u32) callconv(.c) u64 {
    global_txg.journal_entries +%= entry_count;
    global_txg.synced_txg = global_txg.txg;
    return global_txg.synced_txg;
}

pub export fn qnufs_z_txg_current() callconv(.c) u64 {
    return global_txg.txg;
}

pub export fn qnufs_z_extent_add(inode: *QnufsInode, phys: u64, len: u32, checksum: u32) callconv(.c) i32 {
    if (inode.n_extents >= MAX_EXTENTS) return -1;
    const i: usize = inode.n_extents;
    inode.extents[i] = .{ .phys = phys, .len = len, .checksum = checksum, .refcount = 1, .flags = 1 };
    inode.n_extents += 1;
    inode.size += len;
    inode.generation +%= 1;
    return @intCast(i);
}

pub export fn qnufs_z_extent_release(inode: *QnufsInode, idx: u16) callconv(.c) i32 {
    if (idx >= inode.n_extents) return -1;
    var e = &inode.extents[idx];
    if (e.refcount == 0) return 0;
    e.refcount -= 1;
    return e.refcount;
}

pub export fn qnufs_z_inode_init(inode: *QnufsInode, id: u64, mode: u32) callconv(.c) void {
    inode.* = .{};
    inode.id = id;
    inode.mode = mode;
    inode.generation = 1;
}
