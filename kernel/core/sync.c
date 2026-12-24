#include <qnu/sync.h>
#include <qnu/sched.h>

void mutex_init(mutex_t *m) {
    if (!m) return;
    spin_init(&m->lock);
    m->held = false;
}

bool mutex_trylock(mutex_t *m) {
    if (!m) return false;
    spin_lock(&m->lock);
    bool ok = false;
    if (!m->held) {
        m->held = true;
        ok = true;
    }
    spin_unlock(&m->lock);
    return ok;
}

void mutex_lock(mutex_t *m) {
    if (!m) return;
    while (!mutex_trylock(m)) {
        sched_yield();
    }
}

void mutex_unlock(mutex_t *m) {
    if (!m) return;
    spin_lock(&m->lock);
    m->held = false;
    spin_unlock(&m->lock);
}

void sem_init(semaphore_t *s, i32 initial) {
    if (!s) return;
    spin_init(&s->lock);
    s->count = initial;
}

void sem_wait(semaphore_t *s) {
    if (!s) return;
    for (;;) {
        spin_lock(&s->lock);
        if (s->count > 0) {
            s->count--;
            spin_unlock(&s->lock);
            return;
        }
        spin_unlock(&s->lock);
        sched_yield();
    }
}

void sem_post(semaphore_t *s) {
    if (!s) return;
    spin_lock(&s->lock);
    s->count++;
    spin_unlock(&s->lock);
}

void rwlock_init(rwlock_t *rw) {
    if (!rw) return;
    spin_init(&rw->lock);
    rw->readers = 0;
    rw->writer = false;
}

void rwlock_read_lock(rwlock_t *rw) {
    if (!rw) return;
    for (;;) {
        spin_lock(&rw->lock);
        if (!rw->writer) {
            rw->readers++;
            spin_unlock(&rw->lock);
            return;
        }
        spin_unlock(&rw->lock);
        sched_yield();
    }
}

void rwlock_read_unlock(rwlock_t *rw) {
    if (!rw) return;
    spin_lock(&rw->lock);
    if (rw->readers > 0) rw->readers--;
    spin_unlock(&rw->lock);
}

void rwlock_write_lock(rwlock_t *rw) {
    if (!rw) return;
    for (;;) {
        spin_lock(&rw->lock);
        if (!rw->writer && rw->readers == 0) {
            rw->writer = true;
            spin_unlock(&rw->lock);
            return;
        }
        spin_unlock(&rw->lock);
        sched_yield();
    }
}

void rwlock_write_unlock(rwlock_t *rw) {
    if (!rw) return;
    spin_lock(&rw->lock);
    rw->writer = false;
    spin_unlock(&rw->lock);
}
