// kernel/include/qnu/cpu.h: defines cpu_info_init, cpu_info_dump, cpu_has_apic.
#ifndef QNU_CPU_H
#define QNU_CPU_H
#include <qnu/types.h>
void cpu_info_init(void);
void cpu_info_dump(void);
bool cpu_has_apic(void);
const char *cpu_get_vendor(void);
#endif
