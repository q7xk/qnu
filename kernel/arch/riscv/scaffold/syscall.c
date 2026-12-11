#include <qnu/types.h>
/* QNU riscv syscall scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_syscall_init(void){ return 0; }
int qnu_riscv_syscall_supported(void){ return 0; }
const char *qnu_riscv_syscall_name(void){ return "riscv syscall scaffold"; }
