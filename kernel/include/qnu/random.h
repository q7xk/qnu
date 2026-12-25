// kernel/include/qnu/random.h: defines random_init, random_stir, random_u64.
#ifndef QNU_RANDOM_H
#define QNU_RANDOM_H

#include <qnu/types.h>

void random_init(void);
void random_stir(u64 entropy);
u64 random_u64(void);
usize random_bytes(void *buf, usize len);

#endif
