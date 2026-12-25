// kernel/arch/arm/scaffold/syscall.c: QNU syscall source module.
#include <qnu/types.h>
/* QNU arm syscall scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_syscall_init(void){ return 0; }
int qnu_arm_syscall_supported(void){ return 0; }
const char *qnu_arm_syscall_name(void){ return "arm syscall scaffold"; }
