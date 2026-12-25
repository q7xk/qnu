// kernel/arch/aarch64/scaffold/syscall.c: defines qnu_aarch64_syscall_init, qnu_aarch64_syscall_supported, qnu_aarch64_syscall_name.
#include <qnu/types.h>
/* QNU aarch64 syscall scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_syscall_init(void){ return 0; }
int qnu_aarch64_syscall_supported(void){ return 0; }
const char *qnu_aarch64_syscall_name(void){ return "aarch64 syscall scaffold"; }
