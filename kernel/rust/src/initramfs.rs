// kernel/rust/src/initramfs.rs: defines initramfs_load.
use core::ffi::c_void;
use crate::vfs::{vfs_create, vfs_mkdir, vfs_write, VfsNode, VFS_FILE};

#[repr(C, packed)]
struct CpioNewc {
    c_magic: [u8; 6],
    c_ino: [u8; 8],
    c_mode: [u8; 8],
    c_uid: [u8; 8],
    c_gid: [u8; 8],
    c_nlink: [u8; 8],
    c_mtime: [u8; 8],
    c_filesize: [u8; 8],
    c_devmajor: [u8; 8],
    c_devminor: [u8; 8],
    c_rdevmajor: [u8; 8],
    c_rdevminor: [u8; 8],
    c_namesize: [u8; 8],
    c_check: [u8; 8],
}

extern "C" {
    fn log_printf(fmt: *const u8, ...);
}

fn hexn(s: &[u8]) -> u32 {
    let mut v = 0u32;
    for &c in s {
        v <<= 4;
        if c >= b'0' && c <= b'9' {
            v |= (c - b'0') as u32;
        } else if c >= b'a' && c <= b'f' {
            v |= (c - b'a' + 10) as u32;
        } else if c >= b'A' && c <= b'F' {
            v |= (c - b'A' + 10) as u32;
        }
    }
    v
}

#[no_mangle]
pub unsafe extern "C" fn initramfs_load(blob: *const u8, size: u64) -> i32 {
    if blob.is_null() {
        return 0;
    }
    let mut off = 0u64;
    let mut files = 0i32;
    let hdr_sz = core::mem::size_of::<CpioNewc>() as u64;
    while off + hdr_sz < size {
        let h = &*(blob.add(off as usize) as *const CpioNewc);
        if &h.c_magic != b"070701" {
            break;
        }
        let namesz = hexn(&h.c_namesize) as u64;
        let filesz = hexn(&h.c_filesize) as u64;
        let name_off = off + hdr_sz;
        if name_off + namesz > size {
            break;
        }
        let name = blob.add(name_off as usize);
        if namesz >= 11
            && *name.add(0) == b'T'
            && *name.add(1) == b'R'
            && *name.add(2) == b'A'
            && *name.add(3) == b'I'
            && *name.add(4) == b'L'
            && *name.add(5) == b'E'
            && *name.add(6) == b'R'
        {
            break;
        }
        let data_off = (name_off + namesz + 3) & !3u64;
        if data_off.saturating_add(filesz) > size {
            break;
        }
        let mut path = [0u8; 128];
        let mut pi = 0usize;
        path[pi] = b'/';
        pi += 1;
        let mut i = 0usize;
        while *name.add(i) != 0 && pi < 126 {
            let ch = *name.add(i);
            if !(i == 0 && ch == b'.') && !(i == 1 && ch == b'/') {
                path[pi] = ch;
                pi += 1;
            }
            i += 1;
        }
        path[pi] = 0;
        if filesz > 0 {
            let n: *mut VfsNode = vfs_create(path.as_ptr(), VFS_FILE);
            if !n.is_null() {
                vfs_write(n, 0, blob.add(data_off as usize) as *const c_void, filesz);
            }
        } else {
            vfs_mkdir(path.as_ptr());
        }
        files += 1;
        off = (data_off + filesz + 3) & !3u64;
    }
    log_printf(b"[OK] initramfs loaded (%d entries)\n\0".as_ptr(), files);
    files
}
