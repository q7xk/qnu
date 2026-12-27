// kernel/rust/src/tty.rs: terminal line discipline state (tty_init, tty_get, tty_push_in).
const TTY_ICANON: u32 = 0x01;
const TTY_ECHO: u32 = 0x02;
const TTY_ISIG: u32 = 0x04;
const TTY_BUF_SIZE: usize = 1024;

const POSIX_SIGINT: i32 = 2;
const POSIX_SIGQUIT: i32 = 3;
const POSIX_SIGTSTP: i32 = 20;

#[repr(C)]
pub struct Tty {
    pub flags: u32,
    pub fg_pgid: i32,
    pub sid: i32,
    pub in_buf: [u8; TTY_BUF_SIZE],
    pub in_head: u32,
    pub in_tail: u32,
    pub line_buf: [u8; 256],
    pub line_len: u32,
}

static mut MAIN_TTY: Tty = Tty {
    flags: 0,
    fg_pgid: 0,
    sid: 0,
    in_buf: [0; TTY_BUF_SIZE],
    in_head: 0,
    in_tail: 0,
    line_buf: [0; 256],
    line_len: 0,
};

extern "C" {
    fn log_ok(msg: *const u8);
    fn signal_kill_pgid(pgid: i32, sig: i32) -> i32;
    fn console_putc(c: u8);
    fn serial_putc(c: u8);
}

unsafe fn tty_write_inner(buf: *const u8, len: u32) -> i32 {
    if buf.is_null() {
        return -1;
    }
    let mut i: u32 = 0;
    while i < len {
        console_putc(*buf.add(i as usize));
        serial_putc(*buf.add(i as usize));
        i += 1;
    }
    len as i32
}

unsafe fn tty_push_in(c: u8) {
    let next = (MAIN_TTY.in_head + 1) % (TTY_BUF_SIZE as u32);
    if next != MAIN_TTY.in_tail {
        MAIN_TTY.in_buf[MAIN_TTY.in_head as usize] = c;
        MAIN_TTY.in_head = next;
    }
}

#[no_mangle]
pub unsafe extern "C" fn tty_init() {
    MAIN_TTY.flags = TTY_ICANON | TTY_ECHO | TTY_ISIG;
    MAIN_TTY.fg_pgid = 1;
    MAIN_TTY.sid = 1;
    MAIN_TTY.in_head = 0;
    MAIN_TTY.in_tail = 0;
    MAIN_TTY.line_len = 0;
    log_ok(b"TTY subsystem initialized (canonical/raw, job control)\0".as_ptr());
}

#[no_mangle]
pub unsafe extern "C" fn tty_get() -> *mut Tty {
    &mut MAIN_TTY
}

#[no_mangle]
pub unsafe extern "C" fn tty_input_char(c: u8) {
    if (MAIN_TTY.flags & TTY_ISIG) != 0 {
        if c == 0x03 {
            if (MAIN_TTY.flags & TTY_ECHO) != 0 {
                tty_write_inner(b"^C\n\0".as_ptr(), 3);
            }
            signal_kill_pgid(MAIN_TTY.fg_pgid, POSIX_SIGINT);
            MAIN_TTY.line_len = 0;
            return;
        }
        if c == 0x1A {
            if (MAIN_TTY.flags & TTY_ECHO) != 0 {
                tty_write_inner(b"^Z\n\0".as_ptr(), 3);
            }
            signal_kill_pgid(MAIN_TTY.fg_pgid, POSIX_SIGTSTP);
            return;
        }
        if c == 0x1C {
            if (MAIN_TTY.flags & TTY_ECHO) != 0 {
                tty_write_inner(b"^\\\n\0".as_ptr(), 3);
            }
            signal_kill_pgid(MAIN_TTY.fg_pgid, POSIX_SIGQUIT);
            MAIN_TTY.line_len = 0;
            return;
        }
    }

    if (MAIN_TTY.flags & TTY_ICANON) != 0 {
        if c == b'\x08' || c == 0x7F {
            if MAIN_TTY.line_len > 0 {
                MAIN_TTY.line_len -= 1;
                if (MAIN_TTY.flags & TTY_ECHO) != 0 {
                    tty_write_inner(b"\x08 \x08\0".as_ptr(), 3);
                }
            }
            return;
        }
        if (MAIN_TTY.flags & TTY_ECHO) != 0 {
            tty_write_inner(&c, 1);
        }
        if MAIN_TTY.line_len < 255 {
            let pos = MAIN_TTY.line_len as usize;
            MAIN_TTY.line_buf[pos] = c;
            MAIN_TTY.line_len += 1;
        }
        if c == b'\n' || c == b'\r' {
            let mut i: u32 = 0;
            while i < MAIN_TTY.line_len {
                tty_push_in(MAIN_TTY.line_buf[i as usize]);
                i += 1;
            }
            MAIN_TTY.line_len = 0;
        }
    } else {
        if (MAIN_TTY.flags & TTY_ECHO) != 0 {
            tty_write_inner(&c, 1);
        }
        tty_push_in(c);
    }
}

#[no_mangle]
pub unsafe extern "C" fn tty_read(buf: *mut u8, len: u32) -> i32 {
    if buf.is_null() {
        return -1;
    }
    let mut n: u32 = 0;
    while n < len && MAIN_TTY.in_tail != MAIN_TTY.in_head {
        *buf.add(n as usize) = MAIN_TTY.in_buf[MAIN_TTY.in_tail as usize];
        MAIN_TTY.in_tail = (MAIN_TTY.in_tail + 1) % (TTY_BUF_SIZE as u32);
        n += 1;
    }
    n as i32
}

#[no_mangle]
pub unsafe extern "C" fn tty_write(buf: *const u8, len: u32) -> i32 {
    tty_write_inner(buf, len)
}

#[no_mangle]
pub unsafe extern "C" fn tty_set_pgid(pgid: i32) -> i32 {
    if pgid <= 0 {
        return -1;
    }
    MAIN_TTY.fg_pgid = pgid;
    0
}

#[no_mangle]
pub unsafe extern "C" fn tty_get_pgid() -> i32 {
    MAIN_TTY.fg_pgid
}
