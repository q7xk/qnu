#ifndef QNU_DEVFS_H
#define QNU_DEVFS_H

#include <qnu/types.h>

void devfs_init(void);
i32 devfs_register(const char *name);
u32 devfs_count(void);

#endif
