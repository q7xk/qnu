//! Kernel ring-buffer pipe pool.
pub const PIPE_MAX: usize = 32;
pub const PIPE_BUF_SIZE: usize = 4096;

#[derive(Copy, Clone)]
struct KernelPipe {
    used: bool,
    r: usize,
    w: usize,
    count: usize,
    buf: [u8; PIPE_BUF_SIZE],
}

const EMPTY_PIPE: KernelPipe = KernelPipe {
    used: false,
    r: 0,
    w: 0,
    count: 0,
    buf: [0u8; PIPE_BUF_SIZE],
};

static mut PIPES: [KernelPipe; PIPE_MAX] = [EMPTY_PIPE; PIPE_MAX];

#[no_mangle]
pub unsafe extern "C" fn qnu_pipe_create() -> i32 {
    let mut i = 0;
    while i < PIPE_MAX {
        if !PIPES[i].used {
            PIPES[i].used = true;
            PIPES[i].r = 0;
            PIPES[i].w = 0;
            PIPES[i].count = 0;
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn qnu_pipe_write(id: i32, src: *const u8, len: usize) -> i32 {
    if id < 0 || id >= PIPE_MAX as i32 || src.is_null() {
        return -1;
    }
    let p = &mut PIPES[id as usize];
    if !p.used {
        return -1;
    }
    let mut written: usize = 0;
    while written < len && p.count < PIPE_BUF_SIZE {
        p.buf[p.w] = *src.add(written);
        p.w = (p.w + 1) % PIPE_BUF_SIZE;
        p.count += 1;
        written += 1;
    }
    written as i32
}

#[no_mangle]
pub unsafe extern "C" fn qnu_pipe_read(id: i32, dst: *mut u8, max_len: usize) -> i32 {
    if id < 0 || id >= PIPE_MAX as i32 || dst.is_null() {
        return -1;
    }
    let p = &mut PIPES[id as usize];
    if !p.used {
        return -1;
    }
    let mut read: usize = 0;
    while read < max_len && p.count > 0 {
        *dst.add(read) = p.buf[p.r];
        p.r = (p.r + 1) % PIPE_BUF_SIZE;
        p.count -= 1;
        read += 1;
    }
    read as i32
}

#[no_mangle]
pub unsafe extern "C" fn qnu_pipe_close(id: i32) -> i32 {
    if id < 0 || id >= PIPE_MAX as i32 {
        return -1;
    }
    PIPES[id as usize].used = false;
    0
}
