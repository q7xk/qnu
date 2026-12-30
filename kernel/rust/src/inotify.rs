//! Linux-style inotify filesystem watch & event queue.
pub const INOTIFY_MAX_WATCHES: usize = 32;
pub const INOTIFY_MAX_EVENTS: usize = 32;

pub const IN_MODIFY: u32 = 0x0000_0002;
pub const IN_CREATE: u32 = 0x0000_0100;
pub const IN_DELETE: u32 = 0x0000_0200;

#[derive(Copy, Clone)]
struct Watch {
    used: bool,
    inode: u64,
    mask: u32,
}

#[repr(C)]
#[derive(Copy, Clone)]
pub struct InotifyEvent {
    pub wd: i32,
    pub mask: u32,
}

const EMPTY_WATCH: Watch = Watch {
    used: false,
    inode: 0,
    mask: 0,
};

const EMPTY_EV: InotifyEvent = InotifyEvent { wd: -1, mask: 0 };

static mut WATCHES: [Watch; INOTIFY_MAX_WATCHES] = [EMPTY_WATCH; INOTIFY_MAX_WATCHES];
static mut EVENTS: [InotifyEvent; INOTIFY_MAX_EVENTS] = [EMPTY_EV; INOTIFY_MAX_EVENTS];
static mut EV_HEAD: usize = 0;
static mut EV_TAIL: usize = 0;
static mut EV_COUNT: usize = 0;

#[no_mangle]
pub unsafe extern "C" fn inotify_add_watch(inode: u64, mask: u32) -> i32 {
    let mut i = 0;
    while i < INOTIFY_MAX_WATCHES {
        if !WATCHES[i].used {
            WATCHES[i] = Watch {
                used: true,
                inode,
                mask,
            };
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn inotify_rm_watch(wd: i32) -> i32 {
    if wd < 0 || wd >= INOTIFY_MAX_WATCHES as i32 {
        return -1;
    }
    WATCHES[wd as usize] = EMPTY_WATCH;
    0
}

#[no_mangle]
pub unsafe extern "C" fn inotify_emit(inode: u64, mask: u32) {
    let mut i = 0;
    while i < INOTIFY_MAX_WATCHES {
        let w = &WATCHES[i];
        if w.used && w.inode == inode && (w.mask & mask) != 0 {
            if EV_COUNT < INOTIFY_MAX_EVENTS {
                EVENTS[EV_TAIL] = InotifyEvent { wd: i as i32, mask };
                EV_TAIL = (EV_TAIL + 1) % INOTIFY_MAX_EVENTS;
                EV_COUNT += 1;
            }
        }
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn inotify_read(out: *mut InotifyEvent, max_events: i32) -> i32 {
    if out.is_null() || max_events <= 0 {
        return -1;
    }
    let mut n: i32 = 0;
    while n < max_events && EV_COUNT > 0 {
        *out.add(n as usize) = EVENTS[EV_HEAD];
        EV_HEAD = (EV_HEAD + 1) % INOTIFY_MAX_EVENTS;
        EV_COUNT -= 1;
        n += 1;
    }
    n
}
