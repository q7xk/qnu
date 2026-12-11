#include <qnu/types.h>
/* QNU riscv64 syscall scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_syscall_init(void){ return 0; }
int qnu_riscv64_syscall_supported(void){ return 0; }
const char *qnu_riscv64_syscall_name(void){ return "riscv64 syscall scaffold"; }
