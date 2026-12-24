#include <qnu/ipc.h>
#include <qnu/spinlock.h>
#include <qnu/log.h>

typedef struct {
    u8 data[IPC_MSG_MAX];
    usize len;
} ipc_msg_t;

typedef struct {
    bool used;
    u32 head;
    u32 tail;
    u32 count;
    ipc_msg_t msgs[IPC_QUEUE_CAP];
} ipc_queue_t;

static ipc_queue_t queues[IPC_MAX_QUEUES];
static spinlock_t ipc_lock = SPINLOCK_INIT;

void ipc_init(void) {
    spin_init(&ipc_lock);
    for (int i = 0; i < IPC_MAX_QUEUES; i++) {
        queues[i].used = false;
        queues[i].head = 0;
        queues[i].tail = 0;
        queues[i].count = 0;
    }
    log_ok("IPC message queues initialized");
}

i32 ipc_create(void) {
    spin_lock(&ipc_lock);
    for (i32 i = 0; i < IPC_MAX_QUEUES; i++) {
        if (!queues[i].used) {
            queues[i].used = true;
            queues[i].head = 0;
            queues[i].tail = 0;
            queues[i].count = 0;
            spin_unlock(&ipc_lock);
            return i;
        }
    }
    spin_unlock(&ipc_lock);
    return -1;
}

i32 ipc_close(i32 qid) {
    if (qid < 0 || qid >= IPC_MAX_QUEUES) return -1;
    spin_lock(&ipc_lock);
    if (!queues[qid].used) {
        spin_unlock(&ipc_lock);
        return -1;
    }
    queues[qid].used = false;
    queues[qid].head = 0;
    queues[qid].tail = 0;
    queues[qid].count = 0;
    spin_unlock(&ipc_lock);
    return 0;
}

i32 ipc_send(i32 qid, const void *data, usize len) {
    if (qid < 0 || qid >= IPC_MAX_QUEUES || (!data && len > 0) || len > IPC_MSG_MAX) {
        return -1;
    }
    spin_lock(&ipc_lock);
    ipc_queue_t *q = &queues[qid];
    if (!q->used || q->count >= IPC_QUEUE_CAP) {
        spin_unlock(&ipc_lock);
        return -1;
    }
    ipc_msg_t *m = &q->msgs[q->tail];
    const u8 *src = (const u8 *)data;
    for (usize i = 0; i < len; i++) {
        m->data[i] = src[i];
    }
    m->len = len;
    q->tail = (q->tail + 1) % IPC_QUEUE_CAP;
    q->count++;
    spin_unlock(&ipc_lock);
    return (i32)len;
}

i32 ipc_recv(i32 qid, void *out, usize max_len) {
    if (qid < 0 || qid >= IPC_MAX_QUEUES || (!out && max_len > 0)) {
        return -1;
    }
    spin_lock(&ipc_lock);
    ipc_queue_t *q = &queues[qid];
    if (!q->used || q->count == 0) {
        spin_unlock(&ipc_lock);
        return -1;
    }
    ipc_msg_t *m = &q->msgs[q->head];
    usize n = m->len < max_len ? m->len : max_len;
    u8 *dst = (u8 *)out;
    for (usize i = 0; i < n; i++) {
        dst[i] = m->data[i];
    }
    q->head = (q->head + 1) % IPC_QUEUE_CAP;
    q->count--;
    spin_unlock(&ipc_lock);
    return (i32)n;
}
