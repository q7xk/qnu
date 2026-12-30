//! Linux 1.0 net/inet/raw.c equivalent: raw IPv4 socket table.
pub const RAW_SOCK_MAX: usize = 8;
pub const RAW_BUF_SIZE: usize = 1500;

#[derive(Copy, Clone)]
struct RawSock {
    used: bool,
    proto: u8,
    rx_len: u16,
    rx_buf: [u8; RAW_BUF_SIZE],
}

const EMPTY_RAW: RawSock = RawSock {
    used: false,
    proto: 0,
    rx_len: 0,
    rx_buf: [0u8; RAW_BUF_SIZE],
};

static mut RAW_SOCKS: [RawSock; RAW_SOCK_MAX] = [EMPTY_RAW; RAW_SOCK_MAX];

#[no_mangle]
pub unsafe extern "C" fn raw_sock_open(proto: u8) -> i32 {
    let mut i = 0;
    while i < RAW_SOCK_MAX {
        if !RAW_SOCKS[i].used {
            RAW_SOCKS[i].used = true;
            RAW_SOCKS[i].proto = proto;
            RAW_SOCKS[i].rx_len = 0;
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn raw_sock_close(id: i32) -> i32 {
    if id < 0 || id >= RAW_SOCK_MAX as i32 {
        return -1;
    }
    RAW_SOCKS[id as usize].used = false;
    RAW_SOCKS[id as usize].rx_len = 0;
    0
}

#[no_mangle]
pub unsafe extern "C" fn raw_sock_deliver(proto: u8, data: *const u8, len: u16) {
    if data.is_null() {
        return;
    }
    let copy_len = if (len as usize) < RAW_BUF_SIZE {
        len
    } else {
        RAW_BUF_SIZE as u16
    };
    let mut i = 0;
    while i < RAW_SOCK_MAX {
        let s = &mut RAW_SOCKS[i];
        if s.used && (s.proto == 0 || s.proto == proto) {
            let mut k: u16 = 0;
            while k < copy_len {
                s.rx_buf[k as usize] = *data.add(k as usize);
                k += 1;
            }
            s.rx_len = copy_len;
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn raw_sock_recv(id: i32, out: *mut u8, max_len: u16) -> i32 {
    if id < 0 || id >= RAW_SOCK_MAX as i32 || out.is_null() {
        return -1;
    }
    let s = &mut RAW_SOCKS[id as usize];
    if !s.used || s.rx_len == 0 {
        return 0;
    }
    let n = if s.rx_len < max_len { s.rx_len } else { max_len };
    let mut i: u16 = 0;
    while i < n {
        *out.add(i as usize) = s.rx_buf[i as usize];
        i += 1;
    }
    s.rx_len = 0;
    n as i32
}
