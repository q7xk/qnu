#ifndef QNU_SYNC_H
#define QNU_SYNC_H

#include <qnu/types.h>
#include <qnu/spinlock.h>

typedef struct {
    spinlock_t lock;
    bool held;
} mutex_t;

typedef struct {
    spinlock_t lock;
    i32 count;
} semaphore_t;

typedef struct {
    spinlock_t lock;
    u32 readers;
    bool writer;
} rwlock_t;

void mutex_init(mutex_t *m);
void mutex_lock(mutex_t *m);
bool mutex_trylock(mutex_t *m);
void mutex_unlock(mutex_t *m);

void sem_init(semaphore_t *s, i32 initial);
void sem_wait(semaphore_t *s);
void sem_post(semaphore_t *s);

void rwlock_init(rwlock_t *rw);
void rwlock_read_lock(rwlock_t *rw);
void rwlock_read_unlock(rwlock_t *rw);
void rwlock_write_lock(rwlock_t *rw);
void rwlock_write_unlock(rwlock_t *rw);

#endif
