//! Raw QNU syscall wrappers for Rust userland (x86_64).
//! Linux-numbered ABI matching kernel/core/syscall.c — written from
//! scratch, no libc involved. All buffers are fixed-size; userland
//! runs without an allocator.

pub const O_RDONLY: i64 = 0;
pub const O_WRONLY: i64 = 1;
pub const O_RDWR: i64 = 2;
pub const O_CREAT: i64 = 64;
pub const O_TRUNC: i64 = 512;

pub const SEEK_SET: i64 = 0;
pub const SEEK_CUR: i64 = 1;
pub const SEEK_END: i64 = 2;

pub fn syscall6(n: i64, a1: i64, a2: i64, a3: i64, a4: i64, a5: i64, a6: i64) -> i64 {
    let mut ret: i64;
    unsafe {
        core::arch::asm!(
            "syscall",
            inlateout("rax") n => ret,
            in("rdi") a1,
            in("rsi") a2,
            in("rdx") a3,
            in("r10") a4,
            in("r8") a5,
            in("r9") a6,
            out("rcx") _,
            out("r11") _,
            options(nostack),
        );
    }
    ret
}

pub fn sys0(n: i64) -> i64 { syscall6(n, 0, 0, 0, 0, 0, 0) }
pub fn sys1(n: i64, a1: i64) -> i64 { syscall6(n, a1, 0, 0, 0, 0, 0) }
pub fn sys2(n: i64, a1: i64, a2: i64) -> i64 { syscall6(n, a1, a2, 0, 0, 0, 0) }
pub fn sys3(n: i64, a1: i64, a2: i64, a3: i64) -> i64 { syscall6(n, a1, a2, a3, 0, 0, 0) }

pub fn is_err(r: i64) -> bool { r < 0 && r >= -4095 }

pub fn read(fd: i32, buf: &mut [u8]) -> i64 {
    sys3(0, fd as i64, buf.as_mut_ptr() as i64, buf.len() as i64)
}

pub fn write_all(fd: i32, mut buf: &[u8]) -> i32 {
    while !buf.is_empty() {
        let r = sys3(1, fd as i64, buf.as_ptr() as i64, buf.len() as i64);
        if is_err(r) || r == 0 {
            return -1;
        }
        buf = &buf[r as usize..];
    }
    0
}

pub fn print_str(s: &str) {
    let _ = write_all(1, s.as_bytes());
}

pub fn eprint_str(s: &str) {
    let _ = write_all(2, s.as_bytes());
}

pub fn print_bytes(b: &[u8]) {
    let _ = write_all(1, b);
}

fn format_u64(mut v: u64, out: &mut [u8; 24]) -> usize {
    if v == 0 {
        out[0] = b'0';
        return 1;
    }
    let mut tmp = [0u8; 24];
    let mut n = 0;
    while v > 0 {
        tmp[n] = b'0' + (v % 10) as u8;
        v /= 10;
        n += 1;
    }
    for i in 0..n {
        out[i] = tmp[n - 1 - i];
    }
    n
}

pub fn print_u64(v: u64) {
    let mut buf = [0u8; 24];
    let n = format_u64(v, &mut buf);
    let _ = write_all(1, &buf[..n]);
}

pub fn print_i64(v: i64) {
    if v < 0 {
        print_str("-");
        print_u64(v.unsigned_abs());
    } else {
        print_u64(v as u64);
    }
}

pub fn eprint_u64(v: u64) {
    let mut buf = [0u8; 24];
    let n = format_u64(v, &mut buf);
    let _ = write_all(2, &buf[..n]);
}

/// Copy a path string into a NUL-terminated stack buffer.
pub fn cpath(path: &str, buf: &mut [u8; 256]) -> i64 {
    let b = path.as_bytes();
    if b.len() >= buf.len() {
        return -1;
    }
    buf[..b.len()].copy_from_slice(b);
    buf[b.len()] = 0;
    buf.as_ptr() as i64
}

pub fn open(path: &str, flags: i64) -> i32 {
    let mut buf = [0u8; 256];
    let p = match cpath(path, &mut buf) {
        v if v >= 0 => v as *const u8,
        _ => return -1,
    };
    let r = sys2(2, p as i64, flags);
    if is_err(r) { -1 } else { r as i32 }
}

pub fn close(fd: i32) -> i32 {
    let r = sys1(3, fd as i64);
    if is_err(r) { -1 } else { 0 }
}

pub fn lseek(fd: i32, off: i64, whence: i64) -> i64 {
    sys3(8, fd as i64, off, whence)
}

pub fn ftruncate(fd: i32, len: i64) -> i32 {
    let r = sys2(77, fd as i64, len);
    if is_err(r) { -1 } else { 0 }
}

pub fn unlink(path: &str) -> i32 {
    call_path1(76, path)
}

pub fn rename(old: &str, new: &str) -> i32 {
    let mut b1 = [0u8; 256];
    let mut b2 = [0u8; 256];
    let p1 = cpath(old, &mut b1);
    let p2 = cpath(new, &mut b2);
    if p1 < 0 || p2 < 0 {
        return -1;
    }
    let r = sys2(82, p1, p2);
    if is_err(r) { -1 } else { 0 }
}

pub fn mkdir(path: &str) -> i32 {
    call_path1(83, path)
}

pub fn rmdir(path: &str) -> i32 {
    call_path1(84, path)
}

pub fn chdir(path: &str) -> i32 {
    call_path1(80, path)
}

pub fn symlink(target: &str, linkpath: &str) -> i32 {
    let mut b1 = [0u8; 256];
    let mut b2 = [0u8; 256];
    let p1 = cpath(target, &mut b1);
    let p2 = cpath(linkpath, &mut b2);
    if p1 < 0 || p2 < 0 {
        return -1;
    }
    let r = sys2(88, p1, p2);
    if is_err(r) { -1 } else { 0 }
}

fn call_path1(n: i64, path: &str) -> i32 {
    let mut buf = [0u8; 256];
    let p = cpath(path, &mut buf);
    if p < 0 {
        return -1;
    }
    let r = sys1(n, p);
    if is_err(r) { -1 } else { 0 }
}

/// Kernel stat layout (120 bytes, kernel/core/syscall.c qnu_stat_t).
#[repr(C)]
#[derive(Copy, Clone)]
pub struct Stat {
    pub dev: u64,
    pub ino: u64,
    pub nlink: u64,
    pub mode: u32,
    pub uid: u32,
    pub gid: u32,
    pub pad: u32,
    pub rdev: u64,
    pub size: i64,
    pub blksize: i64,
    pub blocks: i64,
    pub atime: i64,
    pub mtime: i64,
    pub ctime: i64,
    pub unused: [i64; 3],
}

impl Stat {
    pub fn new() -> Stat {
        Stat {
            dev: 0, ino: 0, nlink: 0, mode: 0, uid: 0, gid: 0, pad: 0,
            rdev: 0, size: 0, blksize: 0, blocks: 0, atime: 0, mtime: 0,
            ctime: 0, unused: [0; 3],
        }
    }
    pub fn is_dir(&self) -> bool { self.mode & 0o170000 == 0o040000 }
    pub fn is_reg(&self) -> bool { self.mode & 0o170000 == 0o100000 }
}

pub fn stat(path: &str, st: &mut Stat) -> i32 {
    let mut buf = [0u8; 256];
    let p = cpath(path, &mut buf);
    if p < 0 {
        return -1;
    }
    let r = sys2(4, p, st as *mut Stat as i64);
    if is_err(r) { -1 } else { 0 }
}

pub fn fstat(fd: i32, st: &mut Stat) -> i32 {
    let r = sys2(5, fd as i64, st as *mut Stat as i64);
    if is_err(r) { -1 } else { 0 }
}

/// One getdents64 entry per call in QNU (reclen returned in rax).
/// Returns 1 = entry filled, 0 = end, -1 = error.
pub fn getdents1(fd: i32, name: &mut [u8], dtype: &mut u8) -> i32 {
    let mut buf = [0u8; 512];
    let r = sys3(217, fd as i64, buf.as_mut_ptr() as i64, buf.len() as i64);
    if is_err(r) || r == 0 {
        return if r == 0 { 0 } else { -1 };
    }
    if (r as usize) < 19 {
        return -1;
    }
    *dtype = buf[18];
    let mut n = 0;
    while 19 + n < buf.len() && buf[19 + n] != 0 && n + 1 < name.len() {
        name[n] = buf[19 + n];
        n += 1;
    }
    if n < name.len() {
        name[n] = 0;
    }
    1
}

pub fn getcwd(buf: &mut [u8]) -> i32 {
    let r = sys2(79, buf.as_mut_ptr() as i64, buf.len() as i64);
    if is_err(r) { -1 } else { r as i32 }
}

pub fn getpid() -> i64 { sys0(39) }
pub fn getuid() -> i64 { sys0(102) }
pub fn getgid() -> i64 { sys0(104) }
pub fn getppid() -> i64 { sys0(110) }

pub fn kill(pid: i64, sig: i64) -> i64 {
    sys2(62, pid, sig)
}

#[repr(C)]
pub struct UtsName {
    pub sysname: [u8; 65],
    pub nodename: [u8; 65],
    pub release: [u8; 65],
    pub version: [u8; 65],
    pub machine: [u8; 65],
}

impl UtsName {
    pub fn field(&self, which: usize) -> &[u8] {
        let base = match which {
            0 => self.sysname.as_ptr(),
            1 => self.nodename.as_ptr(),
            2 => self.release.as_ptr(),
            3 => self.version.as_ptr(),
            _ => self.machine.as_ptr(),
        };
        let mut n = 0;
        while n < 65 && unsafe { *base.add(n) } != 0 {
            n += 1;
        }
        unsafe { core::slice::from_raw_parts(base, n) }
    }
}

pub fn uname(u: &mut UtsName) -> i32 {
    let r = sys1(63, u as *mut UtsName as i64);
    if is_err(r) { -1 } else { 0 }
}

pub fn clock_gettime(sec: &mut i64, nsec: &mut i64) -> i32 {
    #[repr(C)]
    struct Ts {
        sec: i64,
        nsec: i64,
    }
    let mut ts = Ts { sec: 0, nsec: 0 };
    let r = sys2(228, 0, &mut ts as *mut Ts as i64);
    if is_err(r) {
        -1
    } else {
        *sec = ts.sec;
        *nsec = ts.nsec;
        0
    }
}

pub fn nanosleep(sec: i64, nsec: i64) -> i32 {
    #[repr(C)]
    struct Ts {
        sec: i64,
        nsec: i64,
    }
    let req = Ts { sec, nsec };
    let mut rem = Ts { sec: 0, nsec: 0 };
    let r = sys2(35, &req as *const Ts as i64, &mut rem as *mut Ts as i64);
    if is_err(r) { -1 } else { 0 }
}

/// Buffered line reader over an fd (fixed 1024-byte buffer).
pub struct LineReader {
    fd: i32,
    buf: [u8; 1024],
    pos: usize,
    len: usize,
    eof: bool,
}

impl LineReader {
    pub fn new(fd: i32) -> LineReader {
        LineReader {
            fd,
            buf: [0; 1024],
            pos: 0,
            len: 0,
            eof: false,
        }
    }
    fn fill(&mut self) -> bool {
        if self.pos < self.len {
            return true;
        }
        if self.eof {
            return false;
        }
        let r = read(self.fd, &mut self.buf);
        if r <= 0 {
            self.eof = true;
            return false;
        }
        self.len = r as usize;
        self.pos = 0;
        true
    }
    /// Next line including trailing '\n' if present. Returns byte count
    /// (0 at EOF with nothing read). Lines longer than `out` are chunked.
    pub fn next_line(&mut self, out: &mut [u8]) -> usize {
        let mut n = 0;
        loop {
            if !self.fill() {
                break;
            }
            if n >= out.len() {
                break;
            }
            let b = self.buf[self.pos];
            self.pos += 1;
            out[n] = b;
            n += 1;
            if b == b'\n' {
                break;
            }
        }
        n
    }
}

/// Read a whole fd into a caller-provided fixed buffer (truncates at
/// buffer full; QNU files are small). Returns bytes read.
pub fn read_all(fd: i32, out: &mut [u8]) -> usize {
    let mut n = 0;
    loop {
        if n >= out.len() {
            break;
        }
        let r = read(fd, &mut out[n..]);
        if r <= 0 {
            break;
        }
        n += r as usize;
    }
    n
}
