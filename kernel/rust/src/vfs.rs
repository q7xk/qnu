use core::convert::TryFrom;
use core::ffi::c_void;
use crate::rust_crc32;

pub const VFS_FILE: u32 = 1;
pub const VFS_DIR: u32 = 2;
pub const VFS_SUBVOL: u32 = 4;
pub const VFS_COW: u32 = 8;
pub const VFS_SYMLINK: u32 = 32;

#[repr(C)]
pub struct VfsNode {
    pub name: [u8; 64],
    pub node_type: u32,
    pub flags: u32,
    pub size: u64,
    pub data: *mut u8,
    pub cap: u32,
    pub checksum: u32,
    pub parent: *mut VfsNode,
    pub children: *mut VfsNode,
    pub next: *mut VfsNode,
    pub refcount: u32,
    pub mode: u32,
    pub uid: u32,
    pub gid: u32,
    pub fat_backed: u32,
    pub fat_lba: u64,
    pub fat_blk: [u8; 16],
}

static mut ROOT: VfsNode = VfsNode {
    name: [0; 64],
    node_type: VFS_DIR,
    flags: VFS_SUBVOL,
    size: 0,
    data: core::ptr::null_mut(),
    cap: 0,
    checksum: 0,
    parent: core::ptr::null_mut(),
    children: core::ptr::null_mut(),
    next: core::ptr::null_mut(),
    refcount: 1,
    mode: 0o40755,
    uid: 0,
    gid: 0,
    fat_backed: 0,
    fat_lba: 0,
    fat_blk: [0; 16],
};

/// Persistent FAT32 root mount state (set by vfs_mount_fat32 when the
/// target is "/"). Files created directly under / while this is active
/// become FAT-backed on first write (see vfs_write write-through).
static mut FAT_ROOT_ACTIVE: bool = false;
static mut FAT_ROOT_BLK: [u8; 16] = [0; 16];
static mut FAT_ROOT_LBA: u64 = 0;

extern "C" {
    fn kmalloc(size: usize) -> *mut u8;
    fn kfree(p: *mut u8);
    fn log_ok(s: *const u8);
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
    fn fat32_list_root(blk: *const u8, first_lba: u64, names: *mut [u8; 64], max: i32) -> i32;
    fn fat32_read_file(
        blk: *const u8,
        first_lba: u64,
        name: *const u8,
        buf: *mut c_void,
        max: u64,
        out_size: *mut u64,
    ) -> i32;
    fn mount_add(source: *const u8, target: *const u8, fstype: *const u8, first_lba: u64) -> i32;
}

unsafe fn str_eq(a: *const u8, b: *const u8) -> bool {
    let mut i = 0usize;
    loop {
        let ca = *a.add(i);
        let cb = *b.add(i);
        if ca != cb {
            return false;
        }
        if ca == 0 {
            return true;
        }
        i += 1;
    }
}

unsafe fn str_len(s: *const u8) -> usize {
    let mut n = 0usize;
    while *s.add(n) != 0 {
        n += 1;
    }
    n
}

unsafe fn str_cp(dst: *mut u8, src: *const u8, max: usize) {
    if max == 0 {
        return;
    }
    let mut i = 0usize;
    while i < max - 1 && *src.add(i) != 0 {
        *dst.add(i) = *src.add(i);
        i += 1;
    }
    *dst.add(i) = 0;
}

unsafe fn new_node(name: *const u8, node_type: u32, flags: u32) -> *mut VfsNode {
    let n = kmalloc(core::mem::size_of::<VfsNode>()) as *mut VfsNode;
    if n.is_null() {
        return core::ptr::null_mut();
    }
    core::ptr::write_bytes(n as *mut u8, 0, core::mem::size_of::<VfsNode>());
    str_cp((*n).name.as_mut_ptr(), name, 64);
    (*n).node_type = node_type;
    (*n).flags = flags;
    (*n).mode = if node_type == VFS_DIR {
        0o40755
    } else if node_type == VFS_SYMLINK {
        0o120777
    } else {
        0o100644
    };
    (*n).uid = 0;
    (*n).gid = 0;
    n
}

#[no_mangle]
pub unsafe extern "C" fn vfs_init() {
    ROOT.name = [0; 64];
    ROOT.name[0] = b'/';
    ROOT.node_type = VFS_DIR;
    ROOT.flags = VFS_SUBVOL;
    ROOT.size = 0;
    ROOT.data = core::ptr::null_mut();
    ROOT.cap = 0;
    ROOT.checksum = 0;
    ROOT.parent = &mut ROOT as *mut VfsNode;
    ROOT.children = core::ptr::null_mut();
    ROOT.next = core::ptr::null_mut();
    log_ok(b"VFS initialized (btrfs-like ramfs: subvol/cow/checksum)\0".as_ptr());
}

#[no_mangle]
pub unsafe extern "C" fn vfs_root() -> *mut VfsNode {
    &mut ROOT as *mut VfsNode
}

#[no_mangle]
pub unsafe extern "C" fn vfs_node_get(n: *mut VfsNode) {
    if n.is_null() { return; }
    (*n).refcount = (*n).refcount.saturating_add(1);
}

#[no_mangle]
pub unsafe extern "C" fn vfs_node_put(n: *mut VfsNode) {
    if n.is_null() { return; }
    if (*n).refcount == 0 { return; }
    (*n).refcount = (*n).refcount.saturating_sub(1);
    if (*n).refcount == 0 {
        free_node(n);
    }
}

unsafe fn find_child(dir: *mut VfsNode, name: *const u8) -> *mut VfsNode {
    let mut c = (*dir).children;
    while !c.is_null() {
        if str_eq((*c).name.as_ptr(), name) {
            return c;
        }
        c = (*c).next;
    }
    core::ptr::null_mut()
}

#[no_mangle]
unsafe fn dir_path_of(node: *mut VfsNode, buf: *mut u8, cap: usize) -> usize {
    // Full path of `node` itself ("" for ROOT), built from parent chain.
    let mut chain: [*mut VfsNode; 32] = [core::ptr::null_mut(); 32];
    let mut depth = 0usize;
    let mut cur = node;
    while !cur.is_null() && cur != &mut ROOT as *mut VfsNode && depth < 32 {
        chain[depth] = cur;
        depth += 1;
        let par = (*cur).parent;
        if par.is_null() || par == cur {
            break;
        }
        cur = par;
    }
    let mut n = 0usize;
    let mut i = depth;
    while i > 0 {
        i -= 1;
        let name = (*(chain[i])).name.as_ptr();
        if n < cap {
            *buf.add(n) = b'/';
            n += 1;
        }
        let mut j = 0;
        while *name.add(j) != 0 && n < cap {
            *buf.add(n) = *name.add(j);
            n += 1;
            j += 1;
        }
    }
    n
}

unsafe fn lookup_ex(path: *const u8, follow_final: bool, depth: u32) -> *mut VfsNode {
    if path.is_null() || *path == 0 || depth > 8 {
        return core::ptr::null_mut();
    }
    if str_eq(path, b"/\0".as_ptr()) {
        return &mut ROOT as *mut VfsNode;
    }
    let mut cur = &mut ROOT as *mut VfsNode;
    let mut i = if *path == b'/' { 1usize } else { 0usize };
    loop {
        while *path.add(i) == b'/' {
            i += 1;
        }
        if *path.add(i) == 0 {
            break;
        }
        let mut j = i;
        while *path.add(j) != 0 && *path.add(j) != b'/' {
            j += 1;
        }
        let mut k = j;
        while *path.add(k) == b'/' {
            k += 1;
        }
        let has_more = *path.add(k) != 0;
        let clen = j - i;
        if clen == 1 && *path.add(i) == b'.' {
            i = j;
            continue;
        }
        if clen == 2 && *path.add(i) == b'.' && *path.add(i + 1) == b'.' {
            let par = (*cur).parent;
            if !par.is_null() {
                cur = par;
            }
            i = j;
            continue;
        }
        if (*cur).node_type != VFS_DIR {
            return core::ptr::null_mut();
        }
        let mut part = [0u8; 64];
        let cp = core::cmp::min(clen, 63);
        let mut t = 0;
        while t < cp {
            part[t] = *path.add(i + t);
            t += 1;
        }
        part[t] = 0;
        let next = find_child(cur, part.as_ptr());
        if next.is_null() {
            return core::ptr::null_mut();
        }
        if (*next).node_type == VFS_SYMLINK && (has_more || follow_final) {
            let tdata = (*next).data;
            if tdata.is_null() {
                return core::ptr::null_mut();
            }
            let tlen = (*next).size as usize;
            let mut newpath = [0u8; 512];
            let np0 = newpath.as_mut_ptr();
            let mut np = 0usize;
            if tlen > 0 && *tdata == b'/' {
                let mut x = 0;
                while x < tlen && np < 500 {
                    *np0.add(np) = *tdata.add(x);
                    np += 1;
                    x += 1;
                }
            } else {
                np = dir_path_of(cur, np0, 480);
                if np < 500 {
                    *np0.add(np) = b'/';
                    np += 1;
                }
                let mut x = 0;
                while x < tlen && np < 500 {
                    *np0.add(np) = *tdata.add(x);
                    np += 1;
                    x += 1;
                }
            }
            if has_more {
                if np < 500 {
                    *np0.add(np) = b'/';
                    np += 1;
                }
                let mut x = k;
                while *path.add(x) != 0 && np < 511 {
                    *np0.add(np) = *path.add(x);
                    np += 1;
                    x += 1;
                }
            }
            if np >= 512 {
                return core::ptr::null_mut();
            }
            *np0.add(np) = 0;
            return lookup_ex(newpath.as_ptr(), follow_final, depth + 1);
        }
        cur = next;
        i = j;
    }
    cur
}

#[no_mangle]
pub unsafe extern "C" fn vfs_lookup(path: *const u8) -> *mut VfsNode {
    lookup_ex(path, true, 0)
}

#[no_mangle]
pub unsafe extern "C" fn vfs_lookup_nofollow(path: *const u8) -> *mut VfsNode {
    lookup_ex(path, false, 0)
}

unsafe fn split_parent(
    path: *const u8,
    parent: *mut u8,
    ps: usize,
    name: *mut u8,
    ns: usize,
) -> bool {
    if path.is_null() || *path != b'/' {
        return false;
    }
    let len = str_len(path);
    let mut last: isize = -1;
    for i in 0..len {
        if *path.add(i) == b'/' {
            last = i as isize;
        }
    }
    if last <= 0 {
        str_cp(parent, b"/\0".as_ptr(), ps);
        str_cp(name, path.add(1), ns);
    } else {
        let last_u = last as usize;
        let mut j = 0usize;
        while j < last_u && j < ps - 1 {
            *parent.add(j) = *path.add(j);
            j += 1;
        }
        *parent.add(j) = 0;
        str_cp(name, path.add(last_u + 1), ns);
    }
    true
}

#[no_mangle]
pub unsafe extern "C" fn vfs_mkdir(path: *const u8) -> *mut VfsNode {
    vfs_create(path, VFS_DIR)
}

#[no_mangle]
pub unsafe extern "C" fn vfs_create(path: *const u8, node_type: u32) -> *mut VfsNode {
    let mut parent = [0u8; 128];
    let mut name = [0u8; 64];
    if !split_parent(path, parent.as_mut_ptr(), 128, name.as_mut_ptr(), 64) {
        return core::ptr::null_mut();
    }
    let dir = vfs_lookup(parent.as_ptr());
    if dir.is_null() || (*dir).node_type != VFS_DIR {
        return core::ptr::null_mut();
    }
    let ex = find_child(dir, name.as_ptr());
    if !ex.is_null() {
        return ex;
    }
    let flags = if node_type == VFS_FILE { VFS_COW } else { 0 };
    let n = new_node(name.as_ptr(), node_type, flags);
    if n.is_null() {
        return core::ptr::null_mut();
    }
    (*n).parent = dir;
    (*n).next = (*dir).children;
    (*dir).children = n;
    (*n).refcount = 1;
    n
}

#[no_mangle]
pub unsafe extern "C" fn vfs_subvol_create(path: *const u8) -> *mut VfsNode {
    let n = vfs_create(path, VFS_DIR);
    if !n.is_null() {
        (*n).flags |= VFS_SUBVOL;
    }
    n
}

unsafe fn clone_node(src: *mut VfsNode, parent: *mut VfsNode) -> *mut VfsNode {
    let n = new_node((*src).name.as_ptr(), (*src).node_type, (*src).flags);
    if n.is_null() {
        return core::ptr::null_mut();
    }
    (*n).size = (*src).size;
    (*n).checksum = (*src).checksum;
    (*n).mode = (*src).mode;
    (*n).uid = (*src).uid;
    (*n).gid = (*src).gid;
    (*n).parent = parent;
    /* Copy only the live bytes, not the whole spare capacity. */
    let bytes = (*src).size as usize;
    if !(*src).data.is_null() && bytes > 0 {
        (*n).data = kmalloc(bytes);
        if !(*n).data.is_null() {
            core::ptr::copy_nonoverlapping((*src).data, (*n).data, bytes);
            (*n).cap = bytes as u32;
        }
    }
    let mut prev: *mut VfsNode = core::ptr::null_mut();
    let mut c = (*src).children;
    while !c.is_null() {
        let cc = clone_node(c, n);
        if !cc.is_null() {
            (*cc).next = core::ptr::null_mut();
            if prev.is_null() {
                (*n).children = cc;
            } else {
                (*prev).next = cc;
            }
            prev = cc;
        }
        c = (*c).next;
    }
    n
}

#[no_mangle]
pub unsafe extern "C" fn vfs_snapshot(src: *const u8, dst: *const u8) -> i32 {
    let s = vfs_lookup(src);
    if s.is_null() || ((*s).flags & VFS_SUBVOL) == 0 {
        return -1;
    }
    let mut parent = [0u8; 128];
    let mut name = [0u8; 64];
    if !split_parent(dst, parent.as_mut_ptr(), 128, name.as_mut_ptr(), 64) {
        return -1;
    }
    let dir = vfs_lookup(parent.as_ptr());
    if dir.is_null() || (*dir).node_type != VFS_DIR {
        return -1;
    }
    if !find_child(dir, name.as_ptr()).is_null() {
        return -1;
    }
    let n = clone_node(s, dir);
    if n.is_null() {
        return -1;
    }
    str_cp((*n).name.as_mut_ptr(), name.as_ptr(), 64);
    (*n).parent = dir;
    (*n).next = (*dir).children;
    (*dir).children = n;
    0
}

#[no_mangle]
pub unsafe extern "C" fn vfs_read(
    n: *mut VfsNode,
    off: u64,
    buf: *mut c_void,
    mut len: u64,
) -> i32 {
    if n.is_null() || (*n).node_type != VFS_FILE || buf.is_null() {
        return -1;
    }
    if off >= (*n).size {
        return 0;
    }
    if off + len > (*n).size {
        len = (*n).size - off;
    }
    core::ptr::copy_nonoverlapping((*n).data.add(off as usize), buf as *mut u8, len as usize);
    len as i32
}

#[no_mangle]
pub unsafe extern "C" fn vfs_write(
    n: *mut VfsNode,
    off: u64,
    buf: *const c_void,
    len: u64,
) -> i32 {
    if n.is_null() || (*n).node_type != VFS_FILE || (len > 0 && buf.is_null()) {
        return -1;
    }
    let need = match off.checked_add(len) {
        Some(v) => v,
        None => return -1,
    };
    if ((*n).flags & VFS_COW) != 0 && !(*n).data.is_null() {
        let nc = if need > (*n).cap as u64 {
            match u32::try_from(need.saturating_add(64)) {
                Ok(v) => v,
                Err(_) => return -1,
            }
        } else {
            (*n).cap
        };
        let nd = kmalloc(nc as usize);
        if nd.is_null() {
            return -1;
        }
        core::ptr::copy_nonoverlapping((*n).data, nd, (*n).cap as usize);
        kfree((*n).data); /* CoW replaces the old, private buffer */
        (*n).data = nd;
        (*n).cap = nc;
    } else if need > (*n).cap as u64 {
        let nc = match u32::try_from(need.saturating_add(64)) {
            Ok(v) => v,
            Err(_) => return -1,
        };
        let nd = kmalloc(nc as usize);
        if nd.is_null() {
            return -1;
        }
        if !(*n).data.is_null() && (*n).cap > 0 {
            core::ptr::copy_nonoverlapping((*n).data, nd, (*n).cap as usize);
            kfree((*n).data);
        }
        (*n).data = nd;
        (*n).cap = nc;
    }
    /* Sparse write: zero the hole instead of exposing stale heap. */
    if off > (*n).size && !(*n).data.is_null() {
        core::ptr::write_bytes(
            (*n).data.add((*n).size as usize),
            0,
            (off - (*n).size) as usize,
        );
    }
    if len > 0 {
        core::ptr::copy_nonoverlapping(buf as *const u8, (*n).data.add(off as usize), len as usize);
    }
    if need > (*n).size {
        (*n).size = need;
    }
    /* Defer CRC32 to vfs_checksum/ls/info instead of hashing on every write. */
    (*n).checksum = 0;
    /* FAT write-through: persist FAT-backed files, and files created
     * directly under a FAT32-mounted root, to the backing FAT32
     * volume (root-directory files, 8.3 names — documented v1 limit).
     * A failed write-through reports -1 even though the RAM copy was
     * updated, so callers do not mistake it for durable success. */
    let fat_backed = (*n).fat_backed != 0;
    let root_create =
        !fat_backed && FAT_ROOT_ACTIVE && (*n).parent == &mut ROOT as *mut VfsNode;
    if fat_backed || root_create {
        let (blkname, lba) = if fat_backed {
            ((*n).fat_blk, (*n).fat_lba)
        } else {
            (FAT_ROOT_BLK, FAT_ROOT_LBA)
        };
        if crate::fat32::fat32_write_file(
            blkname.as_ptr(),
            lba,
            (*n).name.as_ptr(),
            (*n).data as *const c_void,
            (*n).size,
        ) != 0
        {
            return -1;
        }
        if root_create {
            (*n).fat_backed = 1;
            (*n).fat_lba = lba;
            (*n).fat_blk = blkname;
        }
    }
    len as i32
}

#[no_mangle]
pub unsafe extern "C" fn vfs_checksum(n: *mut VfsNode) -> u32 {
    if n.is_null() || (*n).node_type != VFS_FILE {
        return 0;
    }
    (*n).checksum = rust_crc32((*n).data, (*n).size);
    (*n).checksum
}

#[no_mangle]
pub unsafe extern "C" fn vfs_ls(path: *const u8) {
    let d = vfs_lookup(path);
    if d.is_null() {
        log_write(b"ls: not found\n\0".as_ptr());
        return;
    }
    if (*d).node_type != VFS_DIR {
        vfs_checksum(d);
        let cow = if ((*d).flags & VFS_COW) != 0 {
            b"[cow]\0".as_ptr()
        } else {
            b"\0".as_ptr()
        };
        log_printf(
            b"%s%s size=%lu cs=%x\n\0".as_ptr(),
            (*d).name.as_ptr(),
            cow,
            (*d).size,
            (*d).checksum,
        );
        return;
    }
    let mut c = (*d).children;
    while !c.is_null() {
        let suf = if (*c).node_type == VFS_DIR {
            b"/\0".as_ptr()
        } else {
            b"\0".as_ptr()
        };
        let sv = if ((*c).flags & VFS_SUBVOL) != 0 {
            b"[subvol]\0".as_ptr()
        } else {
            b"\0".as_ptr()
        };
        let cow = if ((*c).flags & VFS_COW) != 0 {
            b"[cow]\0".as_ptr()
        } else {
            b"\0".as_ptr()
        };
        log_printf(
            b"%s%s%s%s\n\0".as_ptr(),
            (*c).name.as_ptr(),
            suf,
            sv,
            cow,
        );
        c = (*c).next;
    }
}

#[no_mangle]
pub unsafe extern "C" fn vfs_info(path: *const u8) {
    let n = vfs_lookup(path);
    if n.is_null() {
        log_write(b"not found\n\0".as_ptr());
        return;
    }
    let tstr = if (*n).node_type == VFS_DIR {
        b"dir\0".as_ptr()
    } else {
        b"file\0".as_ptr()
    };
    vfs_checksum(n);
    log_printf(
        b"name=%s type=%s flags=%x size=%lu checksum=%x\n\0".as_ptr(),
        (*n).name.as_ptr(),
        tstr,
        (*n).flags,
        (*n).size,
        (*n).checksum,
    );
}

#[no_mangle]
pub unsafe extern "C" fn vfs_readdir(
    dir: *mut VfsNode,
    idx: u32,
    name: *mut u8,
    max: i32,
    node_type: *mut u32,
) -> i32 {
    if dir.is_null() || (*dir).node_type != VFS_DIR || name.is_null() || max <= 0 {
        return -1;
    }
    let mut i = 0u32;
    let mut c = (*dir).children;
    while !c.is_null() {
        if i == idx {
            str_cp(name, (*c).name.as_ptr(), max as usize);
            if !node_type.is_null() {
                *node_type = (*c).node_type;
            }
            return 1;
        }
        c = (*c).next;
        i += 1;
    }
    0
}

/* Recursively release a node's data buffer and the node itself. */
unsafe fn free_node(n: *mut VfsNode) {
    if n.is_null() || n == &mut ROOT as *mut VfsNode {
        return;
    }
    let mut c = (*n).children;
    while !c.is_null() {
        let next = (*c).next;
        free_node(c);
        c = next;
    }
    if !(*n).data.is_null() {
        kfree((*n).data);
    }
    kfree(n as *mut u8);
}

#[no_mangle]
pub unsafe extern "C" fn vfs_remove(path: *const u8) -> i32 {
    let n = lookup_ex(path, false, 0);
    if n.is_null() || n == &mut ROOT as *mut VfsNode {
        return -1;
    }
    if (*n).fat_backed != 0 {
        /* Delete from the backing FAT32 volume first; propagate errors. */
        if crate::fat32::fat32_delete_file(
            (*n).fat_blk.as_ptr(),
            (*n).fat_lba,
            (*n).name.as_ptr(),
        ) != 0
        {
            return -1;
        }
    }
    let dir = (*n).parent;
    if dir.is_null() {
        return -1;
    }
    let mut prev: *mut VfsNode = core::ptr::null_mut();
    let mut c = (*dir).children;
    while !c.is_null() {
        if c == n {
            if !prev.is_null() {
                (*prev).next = (*c).next;
            } else {
                (*dir).children = (*c).next;
            }
            vfs_node_put(n);
            return 0;
        }
        prev = c;
        c = (*c).next;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn vfs_copy(src: *const u8, dst: *const u8) -> i32 {
    let s = vfs_lookup(src);
    if s.is_null() || (*s).node_type != VFS_FILE {
        return -1;
    }
    let mut d = vfs_lookup(dst);
    if d.is_null() {
        d = vfs_create(dst, VFS_FILE);
    }
    if d.is_null() || (*d).node_type != VFS_FILE {
        return -1;
    }
    (*d).size = 0;
    (*d).checksum = 0;
    if vfs_write(d, 0, (*s).data as *const c_void, (*s).size) >= 0 {
        0
    } else {
        -1
    }
}

#[no_mangle]
pub unsafe extern "C" fn vfs_symlink(target: *const u8, linkpath: *const u8) -> i32 {
    if target.is_null() || linkpath.is_null() || *target == 0 {
        return -1;
    }
    let mut parent = [0u8; 128];
    let mut name = [0u8; 64];
    if !split_parent(linkpath, parent.as_mut_ptr(), 128, name.as_mut_ptr(), 64) {
        return -1;
    }
    let dir = vfs_lookup(parent.as_ptr());
    if dir.is_null() || (*dir).node_type != VFS_DIR {
        return -1;
    }
    if !find_child(dir, name.as_ptr()).is_null() {
        return -1; /* EEXIST (syscall layer maps precisely) */
    }
    let n = new_node(name.as_ptr(), VFS_SYMLINK, 0);
    if n.is_null() {
        return -1;
    }
    let tlen = str_len(target);
    let data = kmalloc(tlen + 1);
    if data.is_null() {
        kfree(n as *mut u8);
        return -1;
    }
    let mut i = 0;
    while i < tlen {
        *data.add(i) = *target.add(i);
        i += 1;
    }
    *data.add(tlen) = 0;
    (*n).data = data;
    (*n).size = tlen as u64;
    (*n).cap = (tlen + 1) as u32;
    (*n).parent = dir;
    (*n).next = (*dir).children;
    (*dir).children = n;
    (*n).refcount = 1;
    0
}

#[no_mangle]
pub unsafe extern "C" fn vfs_rename(src: *const u8, dst: *const u8) -> i32 {
    let n = lookup_ex(src, false, 0);
    if n.is_null() || n == &mut ROOT as *mut VfsNode {
        return -1;
    }
    let mut parent = [0u8; 128];
    let mut name = [0u8; 64];
    if !split_parent(dst, parent.as_mut_ptr(), 128, name.as_mut_ptr(), 64) {
        return -1;
    }
    let ndir = vfs_lookup(parent.as_ptr());
    if ndir.is_null() || (*ndir).node_type != VFS_DIR {
        return -1;
    }
    /* Overwriting an existing target must release its data and node. */
    let existing = lookup_ex(dst, false, 0);
    if !existing.is_null() && existing != n {
        let ep = (*existing).parent;
        let mut ep_prev: *mut VfsNode = core::ptr::null_mut();
        let mut ec = if ep.is_null() {
            core::ptr::null_mut()
        } else {
            (*ep).children
        };
        while !ec.is_null() {
            if ec == existing {
                if ep_prev.is_null() {
                    (*ep).children = (*ec).next;
                } else {
                    (*ep_prev).next = (*ec).next;
                }
                break;
            }
            ep_prev = ec;
            ec = (*ec).next;
        }
        free_node(existing);
    }
    let mut prev: *mut VfsNode = core::ptr::null_mut();
    let mut c = (*(*n).parent).children;
    while !c.is_null() {
        if c == n {
            if !prev.is_null() {
                (*prev).next = (*c).next;
            } else {
                (*(*n).parent).children = (*c).next;
            }
            break;
        }
        prev = c;
        c = (*c).next;
    }
    str_cp((*n).name.as_mut_ptr(), name.as_ptr(), 64);
    (*n).parent = ndir;
    (*n).next = (*ndir).children;
    (*ndir).children = n;
    0
}

#[no_mangle]
pub unsafe extern "C" fn vfs_mount_fat32(
    blk: *const u8,
    first_lba: u64,
    mut target: *const u8,
) -> i32 {
    if target.is_null() {
        target = b"/mnt\0".as_ptr();
    }
    vfs_mkdir(target);
    let mut names = [[0u8; 64]; 64];
    let n = fat32_list_root(blk, first_lba, names.as_mut_ptr(), 64);
    if n < 0 {
        return -1;
    }
    let tl = str_len(target);
    for i in 0..n as usize {
        let mut path = [0u8; 160];
        let mut p = 0usize;
        while p < tl && p < 100 {
            path[p] = *target.add(p);
            p += 1;
        }
        if p > 0 && path[p - 1] != b'/' {
            path[p] = b'/';
            p += 1;
        }
        let mut q = 0usize;
        while names[i][q] != 0 && p < 150 {
            path[p] = names[i][q];
            p += 1;
            q += 1;
        }
        path[p] = 0;
        let node = vfs_create(path.as_ptr(), VFS_FILE);
        if node.is_null() {
            continue;
        }
        let tmp = kmalloc(65536);
        if tmp.is_null() {
            continue;
        }
        let mut sz = 0u64;
        if fat32_read_file(
            blk,
            first_lba,
            names[i].as_ptr(),
            tmp as *mut c_void,
            65536,
            &mut sz,
        ) == 0
        {
            /* sz is the declared FAT size and can exceed the 64 KiB
             * bounce buffer: clamp to the allocation. */
            let wsz = if sz > 65536 { 65536 } else { sz };
            if vfs_write(node, 0, tmp as *const c_void, wsz) >= 0 {
                /* Mark FAT-backed for write-through persistence. */
                let mut bi = 0;
                while bi < 15 && *blk.add(bi) != 0 {
                    (*node).fat_blk[bi] = *blk.add(bi);
                    bi += 1;
                }
                (*node).fat_blk[bi] = 0;
                (*node).fat_lba = first_lba;
                (*node).fat_backed = 1;
            }
        }
        kfree(tmp);
    }
    mount_add(blk, target, b"fat32\0".as_ptr(), first_lba);
    if str_eq(target, b"/\0".as_ptr()) {
        let mut bi = 0;
        while bi < 15 && *blk.add(bi) != 0 {
            FAT_ROOT_BLK[bi] = *blk.add(bi);
            bi += 1;
        }
        FAT_ROOT_BLK[bi] = 0;
        FAT_ROOT_LBA = first_lba;
        FAT_ROOT_ACTIVE = true;
    }
    n
}
