//! Linux 1.0 ipc/msg.c equivalent: SysV message queue table.
pub const MSGQ_MAX: usize = 16;
pub const MSG_CAP: usize = 16;
pub const MSG_MAX_BYTES: usize = 128;

#[derive(Copy, Clone)]
struct MsgEntry {
    mtype: i64,
    len: usize,
    data: [u8; MSG_MAX_BYTES],
}

#[derive(Copy, Clone)]
struct MsgQueue {
    used: bool,
    key: u32,
    head: usize,
    tail: usize,
    count: usize,
    msgs: [MsgEntry; MSG_CAP],
}

const EMPTY_MSG: MsgEntry = MsgEntry {
    mtype: 0,
    len: 0,
    data: [0u8; MSG_MAX_BYTES],
};

const EMPTY_Q: MsgQueue = MsgQueue {
    used: false,
    key: 0,
    head: 0,
    tail: 0,
    count: 0,
    msgs: [EMPTY_MSG; MSG_CAP],
};

static mut QUEUES: [MsgQueue; MSGQ_MAX] = [EMPTY_Q; MSGQ_MAX];

#[no_mangle]
pub unsafe extern "C" fn msgget(key: u32) -> i32 {
    let mut i = 0;
    while i < MSGQ_MAX {
        if QUEUES[i].used && QUEUES[i].key == key {
            return i as i32;
        }
        i += 1;
    }
    i = 0;
    while i < MSGQ_MAX {
        if !QUEUES[i].used {
            QUEUES[i] = EMPTY_Q;
            QUEUES[i].used = true;
            QUEUES[i].key = key;
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn msgsnd(qid: i32, mtype: i64, src: *const u8, len: usize) -> i32 {
    if qid < 0 || qid >= MSGQ_MAX as i32 || src.is_null() || len > MSG_MAX_BYTES {
        return -22;
    }
    let q = &mut QUEUES[qid as usize];
    if !q.used || q.count >= MSG_CAP {
        return -11;
    }
    let m = &mut q.msgs[q.tail];
    m.mtype = mtype;
    m.len = len;
    let mut i = 0;
    while i < len {
        m.data[i] = *src.add(i);
        i += 1;
    }
    q.tail = (q.tail + 1) % MSG_CAP;
    q.count += 1;
    0
}

#[no_mangle]
pub unsafe extern "C" fn msgrcv(qid: i32, dst: *mut u8, max_len: usize, out_type: *mut i64) -> i32 {
    if qid < 0 || qid >= MSGQ_MAX as i32 || dst.is_null() {
        return -22;
    }
    let q = &mut QUEUES[qid as usize];
    if !q.used || q.count == 0 {
        return -11;
    }
    let m = &q.msgs[q.head];
    let n = if m.len < max_len { m.len } else { max_len };
    let mut i = 0;
    while i < n {
        *dst.add(i) = m.data[i];
        i += 1;
    }
    if !out_type.is_null() {
        *out_type = m.mtype;
    }
    q.head = (q.head + 1) % MSG_CAP;
    q.count -= 1;
    n as i32
}
