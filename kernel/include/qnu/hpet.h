#ifndef QNU_HPET_H
#define QNU_HPET_H

#include <qnu/types.h>

void hpet_init(void);
bool hpet_available(void);
u64 hpet_read_counter(void);
u64 hpet_freq_hz(void);
u64 hpet_nanos(void);

#endif
