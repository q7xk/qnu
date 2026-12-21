//! QNU native coreutils — a multicall binary written from scratch in
//! Rust (clean-room reimplementation of the classic Unix/GNU utility
//! *behaviours*; no GNU code is copied — see docs/MODULES_RUST.md).
//!
//! Installed under many names (/bin/ls, /bin/cat, ...) from one ELF;
//! dispatch is on basename(argv[0]) (busybox/coreutils multicall
//! style), or on argv[1] when invoked as `utils <tool> ...`.
//! Linked against the C `_start` in user/lib/start.c like the other
//! QNU user programs; runs without an allocator (fixed buffers).

#![no_std]

mod sys;
mod text;

use sys::*;
use text::*;

/* ---- runtime primitives the compiler may emit ---- */

#[no_mangle]
pub unsafe extern "C" fn memcpy(dst: *mut u8, src: *const u8, n: usize) -> *mut u8 {
    let mut i = 0;
    while i < n {
        core::ptr::write_volatile(dst.add(i), core::ptr::read_volatile(src.add(i)));
        i += 1;
    }
    dst
}

#[no_mangle]
pub unsafe extern "C" fn memset(dst: *mut u8, c: i32, n: usize) -> *mut u8 {
    let mut i = 0;
    while i < n {
        core::ptr::write_volatile(dst.add(i), c as u8);
        i += 1;
    }
    dst
}

#[no_mangle]
pub unsafe extern "C" fn memmove(dst: *mut u8, src: *const u8, n: usize) -> *mut u8 {
    if (dst as usize) < (src as usize) {
        let mut i = 0;
        while i < n {
            core::ptr::write_volatile(dst.add(i), core::ptr::read_volatile(src.add(i)));
            i += 1;
        }
    } else {
        let mut i = n;
        while i > 0 {
            i -= 1;
            core::ptr::write_volatile(dst.add(i), core::ptr::read_volatile(src.add(i)));
        }
    }
    dst
}

#[panic_handler]
fn rust_panic(_info: &core::panic::PanicInfo) -> ! {
    eprint_str("utils: panic\n");
    loop {
        unsafe { core::arch::asm!("hlt") }
    }
}

/* ---- shared helpers ---- */

static mut ENVPTR: *const *const u8 = core::ptr::null();

fn envp() -> *const *const u8 {
    unsafe { core::ptr::addr_of!(ENVPTR).read() }
}

fn cstr(ptr: *const u8) -> &'static str {
    if ptr.is_null() {
        return "";
    }
    let mut n = 0;
    while n < 4096 && unsafe { *ptr.add(n) } != 0 {
        n += 1;
    }
    unsafe { core::str::from_utf8_unchecked(core::slice::from_raw_parts(ptr, n)) }
}

fn basename<'a>(path: &'a str) -> &'a str {
    match path.rfind('/') {
        Some(i) => &path[i + 1..],
        None => path,
    }
}

fn has_flag(args: &[&str], ch: u8) -> bool {
    for a in args {
        let b = a.as_bytes();
        if b.len() > 1 && b[0] == b'-' && b[1] != b'-' {
            if b.contains(&ch) {
                return true;
            }
        }
        if *a == "--" {
            break;
        }
    }
    false
}

/// Non-flag arguments (after `--` everything is positional).
fn positionals<'a>(args: &[&'a str], out: &mut [&'a str; 32]) -> usize {
    let mut n = 0;
    let mut bare = false;
    for &a in args {
        if !bare && a == "--" {
            bare = true;
            continue;
        }
        if !bare && a.len() > 1 && a.starts_with('-') {
            continue;
        }
        if n < out.len() {
            out[n] = a;
            n += 1;
        }
    }
    n
}

fn err1(util: &str, path: &str, msg: &str) {
    eprint_str(util);
    eprint_str(": ");
    eprint_str(path);
    eprint_str(": ");
    eprint_str(msg);
    eprint_str("\n");
}

fn open_read(path: &str) -> i32 {
    if path == "-" {
        0
    } else {
        open(path, O_RDONLY)
    }
}

fn copy_stream(fin: i32, fout: i32) -> i32 {
    let mut buf = [0u8; 1024];
    loop {
        let r = read(fin, &mut buf);
        if r < 0 {
            return -1;
        }
        if r == 0 {
            return 0;
        }
        if write_all(fout, &buf[..r as usize]) < 0 {
            return -1;
        }
    }
}

fn join_path(base: &str, name: &str, buf: &mut [u8]) -> Option<usize> {
    let mut n = 0;
    let bb = base.as_bytes();
    let nb = name.as_bytes();
    for &c in bb {
        if n >= buf.len() {
            return None;
        }
        buf[n] = c;
        n += 1;
    }
    if n == 0 || buf[n - 1] != b'/' {
        if n >= buf.len() {
            return None;
        }
        buf[n] = b'/';
        n += 1;
    }
    for &c in nb {
        if n >= buf.len() {
            return None;
        }
        buf[n] = c;
        n += 1;
    }
    Some(n)
}

fn path_str(buf: &[u8]) -> &str {
    unsafe { core::str::from_utf8_unchecked(buf) }
}

fn parse_u64(s: &str) -> Option<u64> {
    if s.is_empty() {
        return None;
    }
    let mut v: u64 = 0;
    for &b in s.as_bytes() {
        if !b.is_ascii_digit() {
            return None;
        }
        v = v.checked_mul(10)?.checked_add((b - b'0') as u64)?;
    }
    Some(v)
}

fn parse_i64(s: &str) -> Option<i64> {
    if let Some(rest) = s.strip_prefix('-') {
        parse_u64(rest).map(|v| -(v as i64))
    } else {
        parse_u64(s).map(|v| v as i64)
    }
}

fn print_octal(v: u32) {
    // small octal printer (mode display)
    let mut buf = [0u8; 12];
    let mut n = 0;
    let mut x = v;
    if x == 0 {
        print_str("0");
        return;
    }
    let mut tmp = [0u8; 12];
    while x > 0 {
        tmp[n] = b'0' + (x & 7) as u8;
        x >>= 3;
        n += 1;
    }
    for i in 0..n {
        buf[i] = tmp[n - 1 - i];
    }
    let _ = write_all(1, &buf[..n]);
}

fn print_hex_pad(v: u64, width: usize) {
    let mut buf = [0u8; 16];
    let mut n = 0;
    let mut x = v;
    if x == 0 {
        buf[0] = b'0';
        n = 1;
    }
    while x > 0 {
        let d = (x & 0xF) as u8;
        buf[n] = if d < 10 { b'0' + d } else { b'a' + d - 10 };
        x >>= 4;
        n += 1;
    }
    for _ in n..width {
        print_str("0");
    }
    let mut i = n;
    while i > 0 {
        i -= 1;
        let _ = write_all(1, &buf[i..i + 1]);
    }
}

static mut BIGBUF: [u8; 65536] = [0; 65536];
static mut BIGBUF2: [u8; 32768] = [0; 32768];

fn bigbuf() -> *mut u8 {
    unsafe { core::ptr::addr_of_mut!(BIGBUF) as *mut u8 }
}
fn bigbuf2() -> *mut u8 {
    unsafe { core::ptr::addr_of_mut!(BIGBUF2) as *mut u8 }
}

/* ---- utilities ---- */

fn util_echo(args: &[&str]) -> i32 {
    let mut newline = true;
    let mut esc = false;
    let mut i = 0;
    while i < args.len() {
        let a = args[i];
        if a == "-n" {
            newline = false;
            i += 1;
        } else if a == "-e" {
            esc = true;
            i += 1;
        } else if a == "-E" {
            esc = false;
            i += 1;
        } else {
            break;
        }
    }
    let mut first = true;
    while i < args.len() {
        if !first {
            print_str(" ");
        }
        first = false;
        if esc {
            let b = args[i].as_bytes();
            let mut j = 0;
            while j < b.len() {
                if b[j] == b'\\' && j + 1 < b.len() {
                    match b[j + 1] {
                        b'n' => print_str("\n"),
                        b't' => print_str("\t"),
                        b'r' => print_str("\r"),
                        b'\\' => print_str("\\"),
                        c => {
                            let _ = write_all(1, &[b'\\', c]);
                        }
                    }
                    j += 2;
                } else {
                    let _ = write_all(1, &b[j..j + 1]);
                    j += 1;
                }
            }
        } else {
            print_str(args[i]);
        }
        i += 1;
    }
    if newline {
        print_str("\n");
    }
    0
}

fn util_cat(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n == 0 {
        return if copy_stream(0, 1) < 0 { 1 } else { 0 };
    }
    let mut rc = 0;
    for &path in pos[..n].iter() {
        let fd = open_read(path);
        if fd < 0 {
            err1("cat", path, "No such file or directory");
            rc = 1;
            continue;
        }
        if copy_stream(fd, 1) < 0 {
            err1("cat", path, "read error");
            rc = 1;
        }
        if fd != 0 {
            close(fd);
        }
    }
    rc
}

fn util_pwd(_args: &[&str]) -> i32 {
    let mut buf = [0u8; 256];
    if getcwd(&mut buf) < 0 {
        eprint_str("pwd: cannot get cwd\n");
        return 1;
    }
    print_bytes(&buf[..buf.iter().position(|&c| c == 0).unwrap_or(buf.len())]);
    print_str("\n");
    0
}

fn util_ls(args: &[&str]) -> i32 {
    let all = has_flag(args, b'a');
    let long = has_flag(args, b'l');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let path = if n > 0 { pos[0] } else { "." };
    let mut st = Stat::new();
    if stat(path, &mut st) < 0 {
        err1("ls", path, "No such file or directory");
        return 1;
    }
    if !st.is_dir() {
        print_str(path);
        print_str("\n");
        return 0;
    }
    let fd = open(path, O_RDONLY);
    if fd < 0 {
        err1("ls", path, "cannot open directory");
        return 1;
    }
    let mut name = [0u8; 128];
    let mut dtype = 0u8;
    loop {
        let r = getdents1(fd, &mut name, &mut dtype);
        if r <= 0 {
            break;
        }
        let end = name.iter().position(|&c| c == 0).unwrap_or(name.len());
        let nm = path_str(&name[..end]);
        if !all && (nm == "." || nm == "..") {
            continue;
        }
        if long {
            let mut child = [0u8; 256];
            let mut est = Stat::new();
            let shown = nm;
            if let Some(m) = join_path(path, nm, &mut child) {
                if stat(path_str(&child[..m]), &mut est) == 0 {
                    print_str(if est.is_dir() { "d" } else { "-" });
                    print_octal(est.mode & 0o7777);
                    print_str(" ");
                    // size right-aligned in 8
                    let mut szbuf = [0u8; 24];
                    let mut tmp = est.size as u64;
                    let mut digits = [0u8; 20];
                    let mut dn = 0;
                    if tmp == 0 {
                        digits[0] = b'0';
                        dn = 1;
                    }
                    while tmp > 0 {
                        digits[dn] = b'0' + (tmp % 10) as u8;
                        tmp /= 10;
                        dn += 1;
                    }
                    for _ in dn..8 {
                        szbuf[0] = b' ';
                        let _ = write_all(1, &szbuf[..1]);
                    }
                    let mut k = dn;
                    while k > 0 {
                        k -= 1;
                        let _ = write_all(1, &digits[k..k + 1]);
                    }
                    print_str(" ");
                    print_str(shown);
                    print_str("\n");
                    continue;
                }
            }
            print_str("-         ");
            print_str(shown);
            print_str("\n");
        } else {
            print_str(nm);
            print_str("\n");
        }
    }
    close(fd);
    0
}

fn copy_file(src: &str, dst: &str) -> i32 {
    let fin = open(src, O_RDONLY);
    if fin < 0 {
        err1("cp", src, "No such file or directory");
        return 1;
    }
    let fout = open(dst, O_WRONLY | O_CREAT | O_TRUNC);
    if fout < 0 {
        err1("cp", dst, "cannot create");
        close(fin);
        return 1;
    }
    let _ = ftruncate(fout, 0);
    let rc = copy_stream(fin, fout);
    close(fin);
    close(fout);
    if rc < 0 {
        err1("cp", src, "read/write error");
        1
    } else {
        0
    }
}

fn copy_tree(src: &str, dst: &str) -> i32 {
    let mut st = Stat::new();
    if stat(src, &mut st) < 0 {
        err1("cp", src, "No such file or directory");
        return 1;
    }
    if !st.is_dir() {
        return copy_file(src, dst);
    }
    if mkdir(dst) < 0 {
        let mut chk = Stat::new();
        if stat(dst, &mut chk) < 0 || !chk.is_dir() {
            err1("cp", dst, "cannot create directory");
            return 1;
        }
    }
    let fd = open(src, O_RDONLY);
    if fd < 0 {
        return 1;
    }
    let mut names = [[0u8; 64]; 32];
    let mut count = 0usize;
    let mut name = [0u8; 128];
    let mut dtype = 0u8;
    while getdents1(fd, &mut name, &mut dtype) > 0 {
        let end = name.iter().position(|&c| c == 0).unwrap_or(name.len());
        if end == 0 || count >= 32 {
            continue;
        }
        names[count][..end].copy_from_slice(&name[..end]);
        count += 1;
    }
    close(fd);
    let mut rc = 0;
    for i in 0..count {
        let end = names[i].iter().position(|&c| c == 0).unwrap_or(64);
        let nm = path_str(&names[i][..end]);
        if nm == "." || nm == ".." {
            continue;
        }
        let mut sp = [0u8; 256];
        let mut dp = [0u8; 256];
        if let (Some(a), Some(b)) = (join_path(src, nm, &mut sp), join_path(dst, nm, &mut dp)) {
            if copy_tree(path_str(&sp[..a]), path_str(&dp[..b])) != 0 {
                rc = 1;
            }
        }
    }
    rc
}

fn util_cp(args: &[&str]) -> i32 {
    let recursive = has_flag(args, b'r') || has_flag(args, b'R') || has_flag(args, b'a');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n < 2 {
        eprint_str("cp: missing operand\n");
        return 1;
    }
    let dst = pos[n - 1];
    let mut dst_is_dir = false;
    let mut st = Stat::new();
    if stat(dst, &mut st) == 0 && st.is_dir() {
        dst_is_dir = true;
    }
    let mut rc = 0;
    for &src in pos[..n - 1].iter() {
        let target: &str = if dst_is_dir {
            // join dst + basename(src) into the caller's buffer lifetime:
            // use a static-ish stack approach via recursive helper below
            // (handled by copy_into_dir)
            ""
        } else {
            dst
        };
        let _ = target;
        if dst_is_dir {
            if copy_into_dir(src, dst, recursive) != 0 {
                rc = 1;
            }
        } else if recursive {
            if copy_tree(src, dst) != 0 {
                rc = 1;
            }
        } else {
            let mut s2 = Stat::new();
            if stat(src, &mut s2) == 0 && s2.is_dir() {
                err1("cp", src, "is a directory (use -r)");
                rc = 1;
            } else if copy_file(src, dst) != 0 {
                rc = 1;
            }
        }
    }
    rc
}

fn copy_into_dir(src: &str, dir: &str, recursive: bool) -> i32 {
    let base = basename(src);
    let mut buf = [0u8; 256];
    let m = match join_path(dir, base, &mut buf) {
        Some(m) => m,
        None => return 1,
    };
    let dst = path_str(&buf[..m]);
    if recursive {
        copy_tree(src, dst)
    } else {
        let mut s2 = Stat::new();
        if stat(src, &mut s2) == 0 && s2.is_dir() {
            err1("cp", src, "is a directory (use -r)");
            1
        } else {
            copy_file(src, dst)
        }
    }
}

fn rm_tree(path: &str) -> i32 {
    let mut st = Stat::new();
    if stat(path, &mut st) < 0 {
        return -1;
    }
    if !st.is_dir() {
        return unlink(path);
    }
    let fd = open(path, O_RDONLY);
    if fd < 0 {
        return -1;
    }
    let mut names = [[0u8; 64]; 32];
    let mut count = 0usize;
    let mut name = [0u8; 128];
    let mut dtype = 0u8;
    while getdents1(fd, &mut name, &mut dtype) > 0 {
        let end = name.iter().position(|&c| c == 0).unwrap_or(name.len());
        if end == 0 || count >= 32 {
            continue;
        }
        names[count][..end].copy_from_slice(&name[..end]);
        count += 1;
    }
    close(fd);
    let mut rc = 0;
    for i in 0..count {
        let end = names[i].iter().position(|&c| c == 0).unwrap_or(64);
        let nm = path_str(&names[i][..end]);
        if nm == "." || nm == ".." {
            continue;
        }
        let mut buf = [0u8; 256];
        if let Some(m) = join_path(path, nm, &mut buf) {
            if rm_tree(path_str(&buf[..m])) != 0 {
                rc = -1;
            }
        }
    }
    if rmdir(path) < 0 {
        rc = -1;
    }
    rc
}

fn util_rm(args: &[&str]) -> i32 {
    let force = has_flag(args, b'f');
    let recursive = has_flag(args, b'r') || has_flag(args, b'R');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let mut rc = 0;
    for &path in pos[..n].iter() {
        let mut st = Stat::new();
        if stat(path, &mut st) < 0 {
            if !force {
                err1("rm", path, "No such file or directory");
                rc = 1;
            }
            continue;
        }
        if st.is_dir() {
            if !recursive {
                err1("rm", path, "is a directory (use -r)");
                rc = 1;
                continue;
            }
            if rm_tree(path) < 0 {
                err1("rm", path, "cannot remove");
                rc = 1;
            }
        } else if unlink(path) < 0 {
            err1("rm", path, "cannot remove");
            rc = 1;
        }
    }
    rc
}

fn util_mv(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n < 2 {
        eprint_str("mv: missing operand\n");
        return 1;
    }
    let dst = pos[n - 1];
    let mut dst_is_dir = false;
    let mut st = Stat::new();
    if stat(dst, &mut st) == 0 && st.is_dir() {
        dst_is_dir = true;
    }
    let mut rc = 0;
    for &src in pos[..n - 1].iter() {
        if dst_is_dir {
            let mut buf = [0u8; 256];
            if let Some(m) = join_path(dst, basename(src), &mut buf) {
                if mv_one(src, path_str(&buf[..m])) != 0 {
                    rc = 1;
                }
            }
        } else if mv_one(src, dst) != 0 {
            rc = 1;
        }
    }
    rc
}

fn mv_one(src: &str, dst: &str) -> i32 {
    if rename(src, dst) == 0 {
        return 0;
    }
    // Fallback: copy then remove (rename unsupported across parents in VFS).
    if copy_tree(src, dst) == 0 && rm_tree(src) == 0 {
        0
    } else {
        err1("mv", src, "cannot move");
        1
    }
}

fn util_mkdir(args: &[&str]) -> i32 {
    let parents = has_flag(args, b'p');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let mut rc = 0;
    for &path in pos[..n].iter() {
        if parents {
            // create each prefix component
            let mut prefix = [0u8; 256];
            let mut pn = 0usize;
            for &c in path.as_bytes() {
                if c == b'/' && pn > 0 {
                    let _ = mkdir(path_str(&prefix[..pn]));
                }
                if pn < prefix.len() {
                    prefix[pn] = c;
                    pn += 1;
                }
            }
            let _ = mkdir(path);
        } else if mkdir(path) < 0 {
            err1("mkdir", path, "cannot create directory");
            rc = 1;
        }
    }
    rc
}

fn util_rmdir(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let mut rc = 0;
    for &path in pos[..n].iter() {
        if rmdir(path) < 0 {
            err1("rmdir", path, "cannot remove directory");
            rc = 1;
        }
    }
    rc
}

fn util_touch(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let mut rc = 0;
    for &path in pos[..n].iter() {
        let mut st = Stat::new();
        if stat(path, &mut st) == 0 {
            if st.is_dir() {
                continue;
            }
            let fd = open(path, O_WRONLY);
            if fd < 0 {
                err1("touch", path, "cannot touch");
                rc = 1;
            } else {
                close(fd);
            }
        } else {
            let fd = open(path, O_WRONLY | O_CREAT);
            if fd < 0 {
                err1("touch", path, "cannot touch");
                rc = 1;
            } else {
                close(fd);
            }
        }
    }
    rc
}

fn parse_n_flag(args: &[&str], default: i64) -> i64 {
    let mut i = 0;
    while i < args.len() {
        let a = args[i];
        if a == "-n" && i + 1 < args.len() {
            return parse_i64(args[i + 1]).unwrap_or(default);
        }
        if a.len() > 2 && a.starts_with("-n") {
            return parse_i64(&a[2..]).unwrap_or(default);
        }
        if a.len() > 1 && a.starts_with('-') && a[1..].bytes().all(|c| c.is_ascii_digit()) {
            return parse_i64(&a[1..]).unwrap_or(default);
        }
        i += 1;
    }
    default
}

fn util_head(args: &[&str]) -> i32 {
    let limit = parse_n_flag(args, 10);
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n == 0 {
        return head_fd(0, limit);
    }
    let mut rc = 0;
    for &path in pos[..n].iter() {
        let fd = open_read(path);
        if fd < 0 {
            err1("head", path, "No such file or directory");
            rc = 1;
            continue;
        }
        if head_fd(fd, limit) != 0 {
            rc = 1;
        }
        if fd != 0 {
            close(fd);
        }
    }
    rc
}

fn head_fd(fd: i32, limit: i64) -> i32 {
    if limit <= 0 {
        return 0;
    }
    let mut lr = LineReader::new(fd);
    let mut buf = [0u8; 1024];
    let mut left = limit;
    loop {
        let n = lr.next_line(&mut buf);
        if n == 0 {
            break;
        }
        let _ = write_all(1, &buf[..n]);
        if buf[n - 1] == b'\n' {
            left -= 1;
            if left <= 0 {
                break;
            }
        }
    }
    0
}

fn util_tail(args: &[&str]) -> i32 {
    let limit = parse_n_flag(args, 10);
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n == 0 {
        return tail_fd(0, limit);
    }
    let mut rc = 0;
    for &path in pos[..n].iter() {
        let fd = open_read(path);
        if fd < 0 {
            err1("tail", path, "No such file or directory");
            rc = 1;
            continue;
        }
        if tail_fd(fd, limit) != 0 {
            rc = 1;
        }
        if fd != 0 {
            close(fd);
        }
    }
    rc
}

fn tail_fd(fd: i32, limit: i64) -> i32 {
    if limit <= 0 {
        return 0;
    }
    let buf = unsafe { core::slice::from_raw_parts_mut(bigbuf(), 65536) };
    let len = read_all(fd, buf);
    // find start of last `limit` lines
    let mut lines_left = limit;
    let mut start = len;
    let mut i = len;
    // skip trailing newline when scanning backwards
    if i > 0 && buf[i - 1] == b'\n' {
        i -= 1;
    }
    while i > 0 {
        if buf[i - 1] == b'\n' {
            lines_left -= 1;
            if lines_left == 0 {
                start = i;
                break;
            }
        }
        i -= 1;
    }
    if lines_left > 0 {
        start = 0;
    }
    let _ = write_all(1, &buf[start..len]);
    0
}

fn util_wc(args: &[&str]) -> i32 {
    let show_l = has_flag(args, b'l');
    let show_w = has_flag(args, b'w');
    let show_c = has_flag(args, b'c');
    let (sl, sw, sc) = if !show_l && !show_w && !show_c {
        (true, true, true)
    } else {
        (show_l, show_w, show_c)
    };
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let mut total = Stats::default();
    let mut rc = 0;
    let print_stats = |s: &Stats, name: &str| {
        if sl {
            print_u64(s.lines);
            print_str(" ");
        }
        if sw {
            print_u64(s.words);
            print_str(" ");
        }
        if sc {
            print_u64(s.bytes);
            print_str(" ");
        }
        print_str(name);
        print_str("\n");
    };
    if n == 0 {
        let mut s = Stats::default();
        let mut buf = [0u8; 1024];
        loop {
            let r = read(0, &mut buf);
            if r <= 0 {
                break;
            }
            s.push(&buf[..r as usize]);
        }
        print_stats(&s, "");
        return 0;
    }
    for &path in pos[..n].iter() {
        let fd = open_read(path);
        if fd < 0 {
            err1("wc", path, "No such file or directory");
            rc = 1;
            continue;
        }
        let mut s = Stats::default();
        let mut buf = [0u8; 1024];
        loop {
            let r = read(fd, &mut buf);
            if r <= 0 {
                break;
            }
            s.push(&buf[..r as usize]);
        }
        close(fd);
        total.lines += s.lines;
        total.words += s.words;
        total.bytes += s.bytes;
        print_stats(&s, path);
    }
    if n > 1 {
        print_stats(&total, "total");
    }
    rc
}

fn util_grep(args: &[&str]) -> i32 {
    let ci = has_flag(args, b'i');
    let num = has_flag(args, b'n');
    let inv = has_flag(args, b'v');
    let count_only = has_flag(args, b'c');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n < 1 {
        eprint_str("grep: missing pattern\n");
        return 2;
    }
    let pattern = pos[0].as_bytes();
    let files = &pos[1..n];
    let mut any_match = false;
    let mut any_done = false;
    let process = |fd: i32, name: &str, any_match: &mut bool| -> i32 {
        let mut lr = LineReader::new(fd);
        let mut buf = [0u8; 1024];
        let mut lineno: u64 = 0;
        let mut matches: u64 = 0;
        loop {
            let m = lr.next_line(&mut buf);
            if m == 0 {
                break;
            }
            lineno += 1;
            let line = &buf[..m];
            let body = if m > 0 && line[m - 1] == b'\n' { &line[..m - 1] } else { line };
            let hit = if ci {
                contains_ci(body, pattern)
            } else {
                contains(body, pattern)
            };
            let hit = hit ^ inv;
            if hit {
                matches += 1;
                *any_match = true;
                if count_only {
                    continue;
                }
                if num {
                    print_u64(lineno);
                    print_str(":");
                }
                let _ = write_all(1, line);
                if m == 0 || line[m - 1] != b'\n' {
                    print_str("\n");
                }
            }
        }
        if count_only {
            print_u64(matches);
            print_str(" ");
            print_str(name);
            print_str("\n");
        }
        0
    };
    if files.is_empty() {
        process(0, "", &mut any_match);
        any_done = true;
    } else {
        for &path in files.iter() {
            let fd = open_read(path);
            if fd < 0 {
                err1("grep", path, "No such file or directory");
                continue;
            }
            process(fd, path, &mut any_match);
            any_done = true;
            if fd != 0 {
                close(fd);
            }
        }
    }
    let _ = any_done;
    if any_match { 0 } else { 1 }
}

fn find_walk(path: &str, name_pat: Option<&str>, type_filter: u8, matched: &mut bool) {
    let mut st = Stat::new();
    if stat(path, &mut st) < 0 {
        return;
    }
    let base = basename(path);
    let name_ok = match name_pat {
        Some(p) => glob_match(p.as_bytes(), base.as_bytes()),
        None => true,
    };
    let type_ok = type_filter == 0
        || (type_filter == b'd' && st.is_dir())
        || (type_filter == b'f' && st.is_reg());
    if name_ok && type_ok {
        print_str(path);
        print_str("\n");
        *matched = true;
    }
    if !st.is_dir() {
        return;
    }
    let fd = open(path, O_RDONLY);
    if fd < 0 {
        return;
    }
    let mut names = [[0u8; 64]; 32];
    let mut count = 0usize;
    let mut name = [0u8; 128];
    let mut dtype = 0u8;
    while getdents1(fd, &mut name, &mut dtype) > 0 {
        let end = name.iter().position(|&c| c == 0).unwrap_or(name.len());
        if end == 0 || count >= 32 {
            continue;
        }
        names[count][..end].copy_from_slice(&name[..end]);
        count += 1;
    }
    close(fd);
    for i in 0..count {
        let end = names[i].iter().position(|&c| c == 0).unwrap_or(64);
        let nm = path_str(&names[i][..end]);
        if nm == "." || nm == ".." {
            continue;
        }
        let mut buf = [0u8; 256];
        if let Some(m) = join_path(path, nm, &mut buf) {
            find_walk(path_str(&buf[..m]), name_pat, type_filter, matched);
        }
    }
}

fn util_find(args: &[&str]) -> i32 {
    let mut name_pat: Option<&str> = None;
    let mut type_filter = 0u8;
    let mut start = ".";
    let mut i = 0;
    while i < args.len() {
        match args[i] {
            "-name" if i + 1 < args.len() => {
                name_pat = Some(args[i + 1]);
                i += 2;
            }
            "-type" if i + 1 < args.len() => {
                type_filter = args[i + 1].as_bytes().first().copied().unwrap_or(b'f');
                i += 2;
            }
            a if !a.starts_with('-') => {
                start = a;
                i += 1;
            }
            _ => i += 1,
        }
    }
    let mut matched = false;
    find_walk(start, name_pat, type_filter, &mut matched);
    0
}

fn du_walk(path: &str) -> u64 {
    let mut st = Stat::new();
    if stat(path, &mut st) < 0 {
        return 0;
    }
    if !st.is_dir() {
        return st.size as u64;
    }
    let mut total: u64 = st.size as u64;
    let fd = open(path, O_RDONLY);
    if fd < 0 {
        return total;
    }
    let mut names = [[0u8; 64]; 32];
    let mut count = 0usize;
    let mut name = [0u8; 128];
    let mut dtype = 0u8;
    while getdents1(fd, &mut name, &mut dtype) > 0 {
        let end = name.iter().position(|&c| c == 0).unwrap_or(name.len());
        if end == 0 || count >= 32 {
            continue;
        }
        names[count][..end].copy_from_slice(&name[..end]);
        count += 1;
    }
    close(fd);
    for i in 0..count {
        let end = names[i].iter().position(|&c| c == 0).unwrap_or(64);
        let nm = path_str(&names[i][..end]);
        if nm == "." || nm == ".." {
            continue;
        }
        let mut buf = [0u8; 256];
        if let Some(m) = join_path(path, nm, &mut buf) {
            total += du_walk(path_str(&buf[..m]));
        }
    }
    print_u64(total);
    print_str("\t");
    print_str(path);
    print_str("\n");
    total
}

fn util_du(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n == 0 {
        du_walk(".");
        return 0;
    }
    for &p in pos[..n].iter() {
        du_walk(p);
    }
    0
}

fn util_stat(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let mut rc = 0;
    for &path in pos[..n].iter() {
        let mut st = Stat::new();
        if stat(path, &mut st) < 0 {
            err1("stat", path, "No such file or directory");
            rc = 1;
            continue;
        }
        print_str(path);
        print_str(": size=");
        print_u64(st.size as u64);
        print_str(" mode=0");
        print_octal(st.mode);
        print_str(if st.is_dir() {
            " type=directory"
        } else if st.is_reg() {
            " type=file"
        } else {
            " type=other"
        });
        print_str(" ino=");
        print_u64(st.ino);
        print_str(" uid=");
        print_u64(st.uid as u64);
        print_str(" gid=");
        print_u64(st.gid as u64);
        print_str("\n");
    }
    rc
}

fn util_uname(args: &[&str]) -> i32 {
    let all = has_flag(args, b'a');
    let mut u = UtsName {
        sysname: [0; 65],
        nodename: [0; 65],
        release: [0; 65],
        version: [0; 65],
        machine: [0; 65],
    };
    if uname(&mut u) < 0 {
        eprint_str("uname: failed\n");
        return 1;
    }
    let fields: [(u8, usize); 5] = [(b'a', 0), (b's', 0), (b'n', 1), (b'r', 2), (b'v', 3)];
    let _ = fields;
    let show = |idx: usize, flag: u8| {
        if all || has_flag(args, flag) {
            print_bytes(u.field(idx));
            print_str(" ");
        }
    };
    if !all && !has_flag(args, b's') && !has_flag(args, b'n') && !has_flag(args, b'r')
        && !has_flag(args, b'v') && !has_flag(args, b'm') && !has_flag(args, b'o')
    {
        print_bytes(u.field(0));
        print_str("\n");
        return 0;
    }
    show(0, b's');
    show(1, b'n');
    show(2, b'r');
    show(3, b'v');
    show(4, b'm');
    if has_flag(args, b'o') {
        print_bytes(u.field(0));
        print_str(" ");
    }
    print_str("\n");
    0
}

fn util_hostname(_args: &[&str]) -> i32 {
    let mut u = UtsName {
        sysname: [0; 65],
        nodename: [0; 65],
        release: [0; 65],
        version: [0; 65],
        machine: [0; 65],
    };
    if uname(&mut u) < 0 {
        return 1;
    }
    print_bytes(u.field(1));
    print_str("\n");
    0
}

fn util_whoami(args: &[&str]) -> i32 {
    let _ = args;
    if getuid() == 0 {
        print_str("root\n");
    } else {
        print_i64(getuid());
        print_str("\n");
    }
    0
}

fn util_id(_args: &[&str]) -> i32 {
    print_str("uid=");
    print_i64(getuid());
    print_str(" gid=");
    print_i64(getgid());
    print_str("\n");
    0
}

fn util_env(args: &[&str]) -> i32 {
    let _ = args;
    let mut p = envp();
    loop {
        let ptr = unsafe { *p };
        if ptr.is_null() {
            break;
        }
        print_str(cstr(ptr));
        print_str("\n");
        p = unsafe { p.add(1) };
    }
    0
}

fn util_printenv(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let mut p = envp();
    if n == 0 {
        loop {
            let ptr = unsafe { *p };
            if ptr.is_null() {
                break;
            }
            print_str(cstr(ptr));
            print_str("\n");
            p = unsafe { p.add(1) };
        }
        return 0;
    }
    let want = pos[0];
    loop {
        let ptr = unsafe { *p };
        if ptr.is_null() {
            return 1;
        }
        let s = cstr(ptr);
        if let Some(eq) = s.find('=') {
            if &s[..eq] == want {
                print_str(&s[eq + 1..]);
                print_str("\n");
                return 0;
            }
        }
        p = unsafe { p.add(1) };
    }
}

fn util_date(args: &[&str]) -> i32 {
    let mut sec = 0i64;
    let mut nsec = 0i64;
    if clock_gettime(&mut sec, &mut nsec) < 0 {
        eprint_str("date: clock_gettime failed\n");
        return 1;
    }
    for a in args {
        if a.starts_with('+') {
            if *a == "+%s" {
                print_i64(sec);
                print_str("\n");
                return 0;
            }
            eprint_str("date: unsupported format (only +%s)\n");
            return 1;
        }
    }
    let days = sec.div_euclid(86400);
    let tod = sec.rem_euclid(86400);
    let (y, mo, d) = civil_from_days(days);
    print_i64(y);
    print_str("-");
    if mo < 10 { print_str("0"); }
    print_u64(mo as u64);
    print_str("-");
    if d < 10 { print_str("0"); }
    print_u64(d as u64);
    print_str(" ");
    let hh = tod / 3600;
    let mm = (tod % 3600) / 60;
    let ss = tod % 60;
    if hh < 10 { print_str("0"); }
    print_u64(hh as u64);
    print_str(":");
    if mm < 10 { print_str("0"); }
    print_u64(mm as u64);
    print_str(":");
    if ss < 10 { print_str("0"); }
    print_u64(ss as u64);
    print_str(" UTC\n");
    0
}

fn util_sleep(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n == 0 {
        eprint_str("sleep: missing operand\n");
        return 1;
    }
    let a = pos[0];
    let (num, mult): (&str, i64) = match a.chars().last() {
        Some('s') => (&a[..a.len() - 1], 1),
        Some('m') => (&a[..a.len() - 1], 60),
        Some('h') => (&a[..a.len() - 1], 3600),
        Some('d') => (&a[..a.len() - 1], 86400),
        _ => (a, 1),
    };
    // integer part
    let (int_part, frac_part) = match num.find('.') {
        Some(i) => (&num[..i], &num[i + 1..]),
        None => (num, ""),
    };
    let secs: i64 = parse_i64(int_part).unwrap_or(0);
    let mut frac_ns: i64 = 0;
    if !frac_part.is_empty() {
        let mut f: i64 = 0;
        let mut digits = 0;
        for &b in frac_part.as_bytes() {
            if !b.is_ascii_digit() {
                break;
            }
            f = f * 10 + (b - b'0') as i64;
            digits += 1;
        }
        let mut scale = 1i64;
        for _ in 0..digits {
            scale *= 10;
        }
        if scale > 0 {
            frac_ns = f * 1000000000 / scale;
        }
    }
    let total_ns = (secs * mult) * 1000000000 + frac_ns * mult;
    let _ = nanosleep(total_ns / 1000000000, total_ns % 1000000000);
    0
}

fn util_true(_args: &[&str]) -> i32 { 0 }
fn util_false(_args: &[&str]) -> i32 { 1 }

fn util_test(args: &[&str]) -> i32 {
    let mut a: &[&str] = args;
    if !a.is_empty() && a[0] == "[" {
        // strip trailing ] if present
        if !a.is_empty() && a[a.len() - 1] == "]" {
            a = &a[..a.len() - 1];
        }
        a = &a[1..];
    }
    let truthy = |cond: bool| if cond { 0 } else { 1 };
    match a.len() {
        0 => 1,
        1 => truthy(!a[0].is_empty()),
        2 => {
            let mut st = Stat::new();
            match a[0] {
                "-e" => truthy(stat(a[1], &mut st) == 0),
                "-f" => truthy(stat(a[1], &mut st) == 0 && st.is_reg()),
                "-d" => truthy(stat(a[1], &mut st) == 0 && st.is_dir()),
                "-s" => truthy(stat(a[1], &mut st) == 0 && st.size > 0),
                "-z" => truthy(a[1].is_empty()),
                "-n" => truthy(!a[1].is_empty()),
                _ => 2,
            }
        }
        3 => {
            let (x, op, y) = (a[0], a[1], a[2]);
            match op {
                "=" | "==" => truthy(x == y),
                "!=" => truthy(x != y),
                "-eq" | "-ne" | "-lt" | "-le" | "-gt" | "-ge" => {
                    let (Some(p), Some(q)) = (parse_i64(x), parse_i64(y)) else {
                        return 2;
                    };
                    truthy(match op {
                        "-eq" => p == q,
                        "-ne" => p != q,
                        "-lt" => p < q,
                        "-le" => p <= q,
                        "-gt" => p > q,
                        _ => p >= q,
                    })
                }
                _ => 2,
            }
        }
        _ => 2,
    }
}

fn util_kill(args: &[&str]) -> i32 {
    let mut sig: i64 = 15;
    let mut pos = [""; 32];
    let mut i = 0;
    let mut n = 0;
    while i < args.len() {
        let a = args[i];
        if a == "-s" && i + 1 < args.len() {
            sig = parse_signal(args[i + 1]);
            i += 2;
            continue;
        }
        if a.len() > 1 && a.starts_with('-') && a[1..].bytes().all(|c| c.is_ascii_digit()) {
            sig = parse_i64(&a[1..]).unwrap_or(15);
            i += 1;
            continue;
        }
        if n < pos.len() {
            pos[n] = a;
            n += 1;
        }
        i += 1;
    }
    if n == 0 {
        eprint_str("kill: missing pid\n");
        return 2;
    }
    let mut rc = 0;
    for &p in pos[..n].iter() {
        match parse_i64(p) {
            Some(pid) => {
                if is_err(kill(pid, sig)) {
                    err1("kill", p, "no such process");
                    rc = 1;
                }
            }
            None => {
                err1("kill", p, "invalid pid");
                rc = 1;
            }
        }
    }
    rc
}

fn parse_signal(s: &str) -> i64 {
    let name = s.strip_prefix("SIG").unwrap_or(s);
    match name {
        "HUP" => 1, "INT" => 2, "QUIT" => 3, "ILL" => 4, "TRAP" => 5,
        "ABRT" | "IOT" => 6, "BUS" => 7, "FPE" => 8, "KILL" => 9,
        "USR1" => 10, "SEGV" => 11, "USR2" => 12, "PIPE" => 13,
        "ALRM" => 14, "TERM" => 15, "CHLD" => 17, "CONT" => 18,
        "STOP" => 19, "TSTP" => 20,
        _ => parse_i64(s).unwrap_or(15),
    }
}

fn util_hexdump(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let fd = if n > 0 { open_read(pos[0]) } else { 0 };
    if fd < 0 {
        err1("hexdump", pos[0], "No such file or directory");
        return 1;
    }
    let mut buf = [0u8; 16];
    let mut offset: u64 = 0;
    loop {
        let r = read(fd, &mut buf);
        if r <= 0 {
            break;
        }
        let m = r as usize;
        print_hex_pad(offset, 8);
        print_str("  ");
        for i in 0..16 {
            if i < m {
                print_hex_pad(buf[i] as u64, 2);
            } else {
                print_str("   ");
            }
            if i % 2 == 1 {
                print_str(" ");
            }
        }
        print_str(" |");
        for i in 0..m {
            let c = buf[i];
            let _ = write_all(1, &[if (0x20..=0x7e).contains(&c) { c } else { b'.' }]);
        }
        print_str("|\n");
        offset += m as u64;
    }
    if fd != 0 {
        close(fd);
    }
    0
}

fn util_dd(args: &[&str]) -> i32 {
    let mut if_path: Option<&str> = None;
    let mut of_path: Option<&str> = None;
    let mut bs: u64 = 512;
    let mut count: Option<u64> = None;
    for &a in args.iter() {
        if let Some(v) = a.strip_prefix("if=") {
            if_path = Some(v);
        } else if let Some(v) = a.strip_prefix("of=") {
            of_path = Some(v);
        } else if let Some(v) = a.strip_prefix("bs=") {
            bs = parse_u64(v).unwrap_or(512);
        } else if let Some(v) = a.strip_prefix("count=") {
            count = parse_u64(v);
        } else if let Some(_v) = a.strip_prefix("ibs=") {
            // accepted, treated like bs for this simple dd
        } else if let Some(_v) = a.strip_prefix("obs=") {
        } else {
            err1("dd", a, "unknown operand");
            return 1;
        }
    }
    if bs == 0 || bs > 8192 {
        bs = 512;
    }
    let fin = match if_path {
        Some(p) => {
            let fd = open(p, O_RDONLY);
            if fd < 0 {
                err1("dd", p, "No such file or directory");
                return 1;
            }
            fd
        }
        None => 0,
    };
    let fout = match of_path {
        Some(p) => {
            let fd = open(p, O_WRONLY | O_CREAT | O_TRUNC);
            if fd < 0 {
                err1("dd", p, "cannot create");
                return 1;
            }
            let _ = ftruncate(fd, 0);
            fd
        }
        None => 1,
    };
    let mut buf = [0u8; 8192];
    let mut done: u64 = 0;
    let mut full_blocks: u64 = 0;
    loop {
        if let Some(c) = count {
            if done >= c {
                break;
            }
        }
        let want = bs as usize;
        let r = read(fin, &mut buf[..want]);
        if r <= 0 {
            break;
        }
        if write_all(fout, &buf[..r as usize]) < 0 {
            break;
        }
        if (r as usize) == want {
            full_blocks += 1;
        }
        done += 1;
    }
    eprint_u64(full_blocks);
    eprint_str("+0 records in\n");
    eprint_u64(full_blocks);
    eprint_str("+0 records out\n");
    if fin != 0 {
        close(fin);
    }
    if fout != 1 {
        close(fout);
    }
    0
}

fn read_all_input(args: &[&str], util: &str) -> Option<(usize, bool)> {
    // returns (len, opened_fd?) reading into BIGBUF
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let fd = if n > 0 {
        let f = open_read(pos[0]);
        if f < 0 {
            err1(util, pos[0], "No such file or directory");
            return None;
        }
        f
    } else {
        0
    };
    let buf = unsafe { core::slice::from_raw_parts_mut(bigbuf(), 65536) };
    let len = read_all(fd, buf);
    if fd != 0 {
        close(fd);
    }
    Some((len, true))
}

fn util_sort(args: &[&str]) -> i32 {
    let reverse = has_flag(args, b'r');
    let uniq = has_flag(args, b'u');
    let (len, _) = match read_all_input(args, "sort") {
        Some(v) => v,
        None => return 1,
    };
    let buf = unsafe { core::slice::from_raw_parts_mut(bigbuf(), 65536) };
    // line start offsets (static to avoid stack pressure)
    static mut OFFS: [u32; 4096] = [0; 4096];
    let offs = unsafe { &mut *core::ptr::addr_of_mut!(OFFS) };
    let mut nlines = 0usize;
    let mut start = 0usize;
    let mut i = 0;
    while i < len {
        if buf[i] == b'\n' {
            if nlines < offs.len() {
                offs[nlines] = start as u32;
                nlines += 1;
            }
            start = i + 1;
        }
        i += 1;
    }
    if start < len && nlines < offs.len() {
        // final unterminated line
        offs[nlines] = start as u32;
        nlines += 1;
    }
    fn line_range(buf: &[u8], offs: &[u32; 4096], idx: usize) -> (usize, usize) {
        let s = offs[idx] as usize;
        let mut e = s;
        while e < buf.len() && buf[e] != b'\n' {
            e += 1;
        }
        (s, e)
    }
    // insertion sort (small inputs, stable enough)
    for a in 1..nlines {
        let mut b = a;
        while b > 0 {
            let (s1, e1) = line_range(buf, offs, b - 1);
            let (s2, e2) = line_range(buf, offs, b);
            let cmp = cmp_bytes(&buf[s1..e1], &buf[s2..e2]);
            let cmp = if reverse { cmp.reverse() } else { cmp };
            if cmp == core::cmp::Ordering::Greater {
                offs.swap(b - 1, b);
                b -= 1;
            } else {
                break;
            }
        }
    }
    let mut prev: Option<(usize, usize)> = None;
    for idx in 0..nlines {
        let (ls, le) = line_range(buf, offs, idx);
        let l = &buf[ls..le];
        let cur = (ls, le - ls);
        if uniq {
            if let Some(p) = prev {
                if buf[p.0..p.0 + p.1] == *l {
                    continue;
                }
            }
        }
        prev = Some(cur);
        let _ = write_all(1, l);
        print_str("\n");
    }
    0
}

fn util_uniq(args: &[&str]) -> i32 {
    let count_flag = has_flag(args, b'c');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let fd = if n > 0 {
        let f = open_read(pos[0]);
        if f < 0 {
            err1("uniq", pos[0], "No such file or directory");
            return 1;
        }
        f
    } else {
        0
    };
    let mut lr = LineReader::new(fd);
    let mut line = [0u8; 1024];
    let mut prev = [0u8; 1024];
    let mut prev_len = 0usize;
    let mut run: u64 = 0;
    let mut have_prev = false;
    loop {
        let m = lr.next_line(&mut line);
        if m == 0 {
            break;
        }
        if have_prev && line[..m] == prev[..prev_len] {
            run += 1;
            continue;
        }
        if have_prev {
            if count_flag {
                print_u64(run);
                print_str(" ");
            }
            let _ = write_all(1, &prev[..prev_len]);
        }
        prev[..m].copy_from_slice(&line[..m]);
        prev_len = m;
        have_prev = true;
        run = 1;
    }
    if have_prev {
        if count_flag {
            print_u64(run);
            print_str(" ");
        }
        let _ = write_all(1, &prev[..prev_len]);
    }
    if fd != 0 {
        close(fd);
    }
    0
}

fn util_cut(args: &[&str]) -> i32 {
    let mut delim = b'\t';
    let mut fieldspec = "";
    let mut i = 0;
    while i < args.len() {
        let a = args[i];
        if a == "-d" && i + 1 < args.len() {
            delim = args[i + 1].as_bytes()[0];
            i += 2;
        } else if a.starts_with("-d") && a.len() > 2 {
            delim = a.as_bytes()[2];
            i += 1;
        } else if a == "-f" && i + 1 < args.len() {
            fieldspec = args[i + 1];
            i += 2;
        } else if a.starts_with("-f") && a.len() > 2 {
            fieldspec = &a[2..];
            i += 1;
        } else {
            i += 1;
        }
    }
    if fieldspec.is_empty() {
        eprint_str("cut: missing -f field list\n");
        return 1;
    }
    // parse fieldspec into list (single numbers and a-b ranges)
    let mut fields = [0usize; 32];
    let mut nf = 0usize;
    for part in fieldspec.split(',') {
        if nf >= fields.len() {
            break;
        }
        if let Some((lo, hi)) = part.split_once('-') {
            let (Ok(l), Ok(h)) = (lo.parse::<usize>(), hi.parse::<usize>()) else {
                continue;
            };
            let mut f = l;
            while f <= h && nf < fields.len() {
                fields[nf] = f;
                nf += 1;
                f += 1;
            }
        } else if let Ok(f) = part.parse::<usize>() {
            fields[nf] = f;
            nf += 1;
        }
    }
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let fd = if n > 0 {
        let f = open_read(pos[0]);
        if f < 0 {
            err1("cut", pos[0], "No such file or directory");
            return 1;
        }
        f
    } else {
        0
    };
    let mut lr = LineReader::new(fd);
    let mut line = [0u8; 1024];
    let mut out = [0u8; 1024];
    loop {
        let m = lr.next_line(&mut line);
        if m == 0 {
            break;
        }
        let mut first = true;
        for &f in fields[..nf].iter() {
            if !first {
                let _ = write_all(1, &[delim]);
            }
            first = false;
            // cut_field appends newline when source line had one; strip
            // it here and add once after the joined fields.
            let w = cut_field(&line[..m], delim, f, &mut out);
            let body = if w > 0 && out[w - 1] == b'\n' { &out[..w - 1] } else { &out[..w] };
            let _ = write_all(1, body);
        }
        print_str("\n");
    }
    // note: lines without trailing newline gain one (acceptable subset)
    if fd != 0 {
        close(fd);
    }
    0
}

fn util_tr(args: &[&str]) -> i32 {
    let delete = has_flag(args, b'd');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n < 1 {
        eprint_str("tr: missing operand\n");
        return 1;
    }
    let mut set1 = [0u8; 256];
    let n1 = expand_set(pos[0].as_bytes(), &mut set1);
    if delete {
        let mut del = [false; 256];
        build_delete_set(&set1[..n1], &mut del);
        let mut buf = [0u8; 1024];
        loop {
            let r = read(0, &mut buf);
            if r <= 0 {
                break;
            }
            let mut out = [0u8; 1024];
            let mut m = 0;
            for &b in buf[..r as usize].iter() {
                if !del[b as usize] {
                    out[m] = b;
                    m += 1;
                }
            }
            let _ = write_all(1, &out[..m]);
        }
        return 0;
    }
    if n < 2 {
        eprint_str("tr: missing SET2\n");
        return 1;
    }
    let mut set2 = [0u8; 256];
    let n2 = expand_set(pos[1].as_bytes(), &mut set2);
    let mut map = [0u8; 256];
    build_tr_map(&set1[..n1], &set2[..n2], &mut map);
    let mut buf = [0u8; 1024];
    loop {
        let r = read(0, &mut buf);
        if r <= 0 {
            break;
        }
        for b in buf[..r as usize].iter_mut() {
            *b = map[*b as usize];
        }
        let _ = write_all(1, &buf[..r as usize]);
    }
    0
}

fn util_basename(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n == 0 {
        eprint_str("basename: missing operand\n");
        return 1;
    }
    let mut name = pos[0];
    // strip trailing slashes
    while name.len() > 1 && name.ends_with('/') {
        name = &name[..name.len() - 1];
    }
    let base = basename(name);
    let mut out = base;
    if n > 1 && base.len() > pos[1].len() && base.ends_with(pos[1]) {
        out = &base[..base.len() - pos[1].len()];
    }
    print_str(out);
    print_str("\n");
    0
}

fn util_dirname(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n == 0 {
        eprint_str("dirname: missing operand\n");
        return 1;
    }
    let mut path = pos[0];
    while path.len() > 1 && path.ends_with('/') {
        path = &path[..path.len() - 1];
    }
    match path.rfind('/') {
        None => print_str(".\n"),
        Some(0) => print_str("/\n"),
        Some(i) => {
            print_str(&path[..i]);
            print_str("\n");
        }
    }
    0
}

fn util_seq(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    let (first, step, last): (i64, i64, i64) = match n {
        1 => (1, 1, parse_i64(pos[0]).unwrap_or(0)),
        2 => {
            let f = parse_i64(pos[0]).unwrap_or(0);
            let l = parse_i64(pos[1]).unwrap_or(0);
            (f, if l >= f { 1 } else { -1 }, l)
        }
        _ => (
            parse_i64(pos[0]).unwrap_or(0),
            parse_i64(pos[1]).unwrap_or(1),
            parse_i64(pos[2]).unwrap_or(0),
        ),
    };
    if step == 0 {
        eprint_str("seq: step must not be zero\n");
        return 1;
    }
    let mut v = first;
    loop {
        if step > 0 && v > last {
            break;
        }
        if step < 0 && v < last {
            break;
        }
        print_i64(v);
        print_str("\n");
        v += step;
    }
    0
}

fn util_yes(args: &[&str]) -> i32 {
    let line: &[u8] = if args.is_empty() { b"y" } else { args[0].as_bytes() };
    loop {
        let _ = write_all(1, line);
        let _ = write_all(1, b"\n");
    }
}

fn util_diff(args: &[&str]) -> i32 {
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n < 2 {
        eprint_str("diff: missing operand (simple line diff)\n");
        return 2;
    }
    let fa = open_read(pos[0]);
    if fa < 0 {
        err1("diff", pos[0], "No such file or directory");
        return 2;
    }
    let fb = open_read(pos[1]);
    if fb < 0 {
        err1("diff", pos[1], "No such file or directory");
        close(fa);
        return 2;
    }
    let ba = unsafe { core::slice::from_raw_parts_mut(bigbuf(), 65536) };
    let bb = unsafe { core::slice::from_raw_parts_mut(bigbuf2(), 32768) };
    let la = read_all(fa, ba);
    let lb = read_all(fb, bb);
    close(fa);
    close(fb);
    // line ranges per side (offsets into respective buffers)
    static mut OFFA: [u32; 1024] = [0; 1024];
    static mut OFFB: [u32; 1024] = [0; 1024];
    let offa = unsafe { &mut *core::ptr::addr_of_mut!(OFFA) };
    let offb = unsafe { &mut *core::ptr::addr_of_mut!(OFFB) };
    let split = |buf: &[u8], len: usize, offs: &mut [u32; 1024]| -> usize {
        let mut c = 0;
        let mut s = 0;
        let mut i = 0;
        while i < len {
            if buf[i] == b'\n' {
                if c < offs.len() {
                    offs[c] = s as u32;
                    c += 1;
                }
                s = i + 1;
            }
            i += 1;
        }
        if s < len && c < offs.len() {
            offs[c] = s as u32;
            c += 1;
        }
        c
    };
    let na = split(ba, la, offa);
    let nb = split(bb, lb, offb);
    fn line_at<'a>(buf: &'a [u8], len: usize, offs: &[u32; 1024], idx: usize) -> &'a [u8] {
        let s = offs[idx] as usize;
        let mut e = s;
        while e < len && buf[e] != b'\n' {
            e += 1;
        }
        &buf[s..e]
    }
    let mut differ = false;
    let m = core::cmp::max(na, nb);
    for i in 0..m {
        let (a, b): (&[u8], &[u8]) = (
            if i < na { line_at(ba, la, offa, i) } else { &[][..] },
            if i < nb { line_at(bb, lb, offb, i) } else { &[][..] },
        );
        if a != b {
            differ = true;
            if i < na {
                print_str("< ");
                let _ = write_all(1, a);
                print_str("\n");
            }
            if i < nb {
                print_str("> ");
                let _ = write_all(1, b);
                print_str("\n");
            }
        }
    }
    if differ { 1 } else { 0 }
}

const TOOL_LIST: &str = "GNU-style core utilities (QNU Rust multicall): \\
ls cat echo pwd cp mv rm mkdir rmdir touch head tail wc grep find du stat \\
uname hostname whoami id env printenv date sleep true false test kill \\
hexdump dd sort uniq cut tr basename dirname seq yes diff chmod\n";

fn parse_octal(s: &str) -> Option<u32> {
    if s.is_empty() {
        return None;
    }
    let mut v = 0u32;
    for &b in s.as_bytes() {
        if !(b'0'..=b'7').contains(&b) {
            return None;
        }
        v = v * 8 + (b - b'0') as u32;
    }
    Some(v)
}

fn chmod_tree(path: &str, mode: u32) -> i32 {
    let mut sys_path = [0u8; 256];
    let p = match cpath(path, &mut sys_path) {
        v if v >= 0 => v,
        _ => return 1,
    };
    if is_err(sys2(90, p, mode as i64)) {
        return 1;
    }
    let mut st = Stat::new();
    if stat(path, &mut st) == 0 && st.is_dir() {
        let fd = open(path, O_RDONLY);
        if fd >= 0 {
            let mut names = [[0u8; 64]; 32];
            let mut count = 0usize;
            let mut name = [0u8; 128];
            let mut dtype = 0u8;
            while getdents1(fd, &mut name, &mut dtype) > 0 {
                let end = name.iter().position(|&c| c == 0).unwrap_or(name.len());
                if end == 0 || count >= 32 {
                    continue;
                }
                names[count][..end].copy_from_slice(&name[..end]);
                count += 1;
            }
            close(fd);
            for i in 0..count {
                let end = names[i].iter().position(|&c| c == 0).unwrap_or(64);
                let nm = path_str(&names[i][..end]);
                if nm == "." || nm == ".." {
                    continue;
                }
                let mut buf = [0u8; 256];
                if let Some(m) = join_path(path, nm, &mut buf) {
                    chmod_tree(path_str(&buf[..m]), mode);
                }
            }
        }
    }
    0
}

fn util_chmod(args: &[&str]) -> i32 {
    let recursive = has_flag(args, b'R');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n < 2 {
        eprint_str("chmod: missing operand\n");
        return 1;
    }
    let mode = match parse_octal(pos[0]) {
        Some(m) => m,
        None => {
            eprint_str("chmod: invalid mode (octal expected)\n");
            return 1;
        }
    };
    let mut rc = 0;
    for &path in pos[1..n].iter() {
        if recursive {
            if chmod_tree(path, mode) != 0 {
                err1("chmod", path, "cannot change mode");
                rc = 1;
            }
        } else {
            let mut buf = [0u8; 256];
            match cpath(path, &mut buf) {
                v if v >= 0 => {
                    if is_err(sys2(90, v, mode as i64)) {
                        err1("chmod", path, "cannot change mode");
                        rc = 1;
                    }
                }
                _ => rc = 1,
            }
        }
    }
    rc
}

fn util_ln(args: &[&str]) -> i32 {
    let symbolic = has_flag(args, b's');
    let mut pos = [""; 32];
    let n = positionals(args, &mut pos);
    if n < 2 {
        eprint_str("ln: missing operand\n");
        return 1;
    }
    if !symbolic {
        eprint_str("ln: hard links are not supported by this VFS (use ln -s)\n");
        return 1;
    }
    // ln -s TARGET LINK_NAME | ln -s TARGET... DIR
    let mut st = Stat::new();
    let last_is_dir = stat(pos[n - 1], &mut st) == 0 && st.is_dir();
    let mut rc = 0;
    if last_is_dir && n > 2 {
        for &target in pos[..n - 1].iter() {
            let mut buf = [0u8; 256];
            if let Some(m) = join_path(pos[n - 1], basename(target), &mut buf) {
                if symlink(target, path_str(&buf[..m])) < 0 {
                    err1("ln", path_str(&buf[..m]), "cannot create symbolic link");
                    rc = 1;
                }
            }
        }
        return rc;
    }
    if symlink(pos[0], pos[1]) < 0 {
        err1("ln", pos[1], "cannot create symbolic link");
        return 1;
    }
    0
}

fn util_list(_args: &[&str]) -> i32 {
    print_str(TOOL_LIST);
    0
}

/// Dispatch table: (name, fn). Keep in sync with TOOL_LIST.
fn dispatch(name: &str, args: &[&str]) -> i32 {
    match name {
        "ls" => util_ls(args),
        "cat" => util_cat(args),
        "echo" => util_echo(args),
        "pwd" => util_pwd(args),
        "cp" => util_cp(args),
        "mv" => util_mv(args),
        "rm" => util_rm(args),
        "mkdir" => util_mkdir(args),
        "rmdir" => util_rmdir(args),
        "touch" => util_touch(args),
        "head" => util_head(args),
        "tail" => util_tail(args),
        "wc" => util_wc(args),
        "grep" => util_grep(args),
        "find" => util_find(args),
        "du" => util_du(args),
        "stat" => util_stat(args),
        "uname" => util_uname(args),
        "hostname" => util_hostname(args),
        "whoami" => util_whoami(args),
        "id" => util_id(args),
        "env" => util_env(args),
        "printenv" => util_printenv(args),
        "date" => util_date(args),
        "sleep" => util_sleep(args),
        "true" => util_true(args),
        "false" => util_false(args),
        "test" | "[" => util_test(args),
        "kill" => util_kill(args),
        "hexdump" => util_hexdump(args),
        "dd" => util_dd(args),
        "sort" => util_sort(args),
        "uniq" => util_uniq(args),
        "cut" => util_cut(args),
        "tr" => util_tr(args),
        "basename" => util_basename(args),
        "dirname" => util_dirname(args),
        "seq" => util_seq(args),
        "yes" => util_yes(args),
        "diff" => util_diff(args),
        "chmod" => util_chmod(args),
        "ln" => util_ln(args),
        "--help" | "-help" | "help" => util_list(args),
        _ => {
            eprint_str("utils: unknown tool `");
            eprint_str(name);
            eprint_str("` (try `utils` or `/bin/utils`)\n");
            127
        }
    }
}

#[no_mangle]
pub extern "C" fn main(argc: i32, argv: *const *const u8, envp: *const *const u8) -> i32 {
    unsafe { core::ptr::addr_of_mut!(ENVPTR).write(envp) };
    if argc <= 0 || argv.is_null() {
        return util_list(&[]);
    }
    let mut argvs: [&str; 64] = [""; 64];
    let n = core::cmp::min(argc as usize, 64);
    for i in 0..n {
        argvs[i] = cstr(unsafe { *argv.add(i) });
    }
    let argv0 = basename(argvs[0]);
    if argv0 == "utils" || argv0 == "rust-utils" || argv0 == "coreutils" {
        if n < 2 {
            return util_list(&[]);
        }
        return dispatch(argvs[1], &argvs[2..n]);
    }
    dispatch(argv0, &argvs[1..n])
}
