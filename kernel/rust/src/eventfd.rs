//! Linux-style eventfd counter descriptors.
pub const EVENTFD_MAX: usize = 32;

#[derive(Copy, Clone)]
struct EventFd {
    used: bool,
    counter: u64,
}

static mut EVENTFDS: [EventFd; EVENTFD_MAX] = [EventFd {
    used: false,
    counter: 0,
}; EVENTFD_MAX];

#[no_mangle]
pub unsafe extern "C" fn eventfd_create(initval: u64) -> i32 {
    let mut i = 0;
    while i < EVENTFD_MAX {
        if !EVENTFDS[i].used {
            EVENTFDS[i] = EventFd {
                used: true,
                counter: initval,
            };
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn eventfd_write(id: i32, val: u64) -> i32 {
    if id < 0 || id >= EVENTFD_MAX as i32 || !EVENTFDS[id as usize].used {
        return -1;
    }
    EVENTFDS[id as usize].counter = EVENTFDS[id as usize].counter.saturating_add(val);
    0
}

#[no_mangle]
pub unsafe extern "C" fn eventfd_read(id: i32, out: *mut u64) -> i32 {
    if id < 0 || id >= EVENTFD_MAX as i32 || !EVENTFDS[id as usize].used || out.is_null() {
        return -1;
    }
    let e = &mut EVENTFDS[id as usize];
    if e.counter == 0 {
        return -11; /* EAGAIN */
    }
    *out = e.counter;
    e.counter = 0;
    0
}

#[no_mangle]
pub unsafe extern "C" fn eventfd_close(id: i32) -> i32 {
    if id < 0 || id >= EVENTFD_MAX as i32 {
        return -1;
    }
    EVENTFDS[id as usize].used = false;
    EVENTFDS[id as usize].counter = 0;
    0
}
