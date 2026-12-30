//! Linux-style epoll event multiplexing subsystem.
use core::sync::atomic::{AtomicBool, Ordering};

pub const EPOLL_MAX_INSTANCES: usize = 16;
pub const EPOLL_MAX_EVENTS: usize = 32;

pub const EPOLLIN: u32 = 0x001;
pub const EPOLLOUT: u32 = 0x004;
pub const EPOLLERR: u32 = 0x008;
pub const EPOLLHUP: u32 = 0x010;

pub const EPOLL_CTL_ADD: i32 = 1;
pub const EPOLL_CTL_DEL: i32 = 2;
pub const EPOLL_CTL_MOD: i32 = 3;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct EpollEvent {
    pub events: u32,
    pub data: u64,
}

#[derive(Copy, Clone)]
struct EpollEntry {
    active: bool,
    fd: i32,
    events: u32,
    ready: u32,
    data: u64,
}

struct EpollInstance {
    used: bool,
    entries: [EpollEntry; EPOLL_MAX_EVENTS],
}

const EMPTY_ENTRY: EpollEntry = EpollEntry {
    active: false,
    fd: -1,
    events: 0,
    ready: 0,
    data: 0,
};

const EMPTY_INSTANCE: EpollInstance = EpollInstance {
    used: false,
    entries: [EMPTY_ENTRY; EPOLL_MAX_EVENTS],
};

static mut INSTANCES: [EpollInstance; EPOLL_MAX_INSTANCES] = [EMPTY_INSTANCE; EPOLL_MAX_INSTANCES];
static EPOLL_INIT: AtomicBool = AtomicBool::new(false);

#[no_mangle]
pub unsafe extern "C" fn epoll_init() {
    if EPOLL_INIT.swap(true, Ordering::SeqCst) {
        return;
    }
    let mut i = 0;
    while i < EPOLL_MAX_INSTANCES {
        INSTANCES[i] = EMPTY_INSTANCE;
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn epoll_create() -> i32 {
    let mut i = 0;
    while i < EPOLL_MAX_INSTANCES {
        if !INSTANCES[i].used {
            INSTANCES[i].used = true;
            INSTANCES[i].entries = [EMPTY_ENTRY; EPOLL_MAX_EVENTS];
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn epoll_close(epfd: i32) -> i32 {
    if epfd < 0 || epfd >= EPOLL_MAX_INSTANCES as i32 {
        return -1;
    }
    INSTANCES[epfd as usize].used = false;
    0
}

#[no_mangle]
pub unsafe extern "C" fn epoll_ctl(epfd: i32, op: i32, fd: i32, event: *const EpollEvent) -> i32 {
    if epfd < 0 || epfd >= EPOLL_MAX_INSTANCES as i32 || !INSTANCES[epfd as usize].used || fd < 0 {
        return -1;
    }
    let inst = &mut INSTANCES[epfd as usize];
    match op {
        EPOLL_CTL_ADD => {
            if event.is_null() {
                return -1;
            }
            let ev = *event;
            let mut i = 0;
            while i < EPOLL_MAX_EVENTS {
                if !inst.entries[i].active {
                    inst.entries[i] = EpollEntry {
                        active: true,
                        fd,
                        events: ev.events,
                        ready: 0,
                        data: ev.data,
                    };
                    return 0;
                }
                i += 1;
            }
            -1
        }
        EPOLL_CTL_DEL => {
            let mut i = 0;
            while i < EPOLL_MAX_EVENTS {
                if inst.entries[i].active && inst.entries[i].fd == fd {
                    inst.entries[i] = EMPTY_ENTRY;
                    return 0;
                }
                i += 1;
            }
            -1
        }
        EPOLL_CTL_MOD => {
            if event.is_null() {
                return -1;
            }
            let ev = *event;
            let mut i = 0;
            while i < EPOLL_MAX_EVENTS {
                if inst.entries[i].active && inst.entries[i].fd == fd {
                    inst.entries[i].events = ev.events;
                    inst.entries[i].data = ev.data;
                    return 0;
                }
                i += 1;
            }
            -1
        }
        _ => -1,
    }
}

#[no_mangle]
pub unsafe extern "C" fn epoll_notify(fd: i32, mask: u32) {
    let mut i = 0;
    while i < EPOLL_MAX_INSTANCES {
        if INSTANCES[i].used {
            let mut j = 0;
            while j < EPOLL_MAX_EVENTS {
                let e = &mut INSTANCES[i].entries[j];
                if e.active && e.fd == fd {
                    e.ready |= mask & (e.events | EPOLLERR | EPOLLHUP);
                }
                j += 1;
            }
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn epoll_wait(epfd: i32, out: *mut EpollEvent, maxevents: i32) -> i32 {
    if epfd < 0
        || epfd >= EPOLL_MAX_INSTANCES as i32
        || !INSTANCES[epfd as usize].used
        || out.is_null()
        || maxevents <= 0
    {
        return -1;
    }
    let inst = &mut INSTANCES[epfd as usize];
    let mut count: i32 = 0;
    let mut i = 0;
    while i < EPOLL_MAX_EVENTS && count < maxevents {
        let e = &mut inst.entries[i];
        if e.active && e.ready != 0 {
            *out.add(count as usize) = EpollEvent {
                events: e.ready,
                data: e.data,
            };
            e.ready = 0;
            count += 1;
        }
        i += 1;
    }
    count
}
