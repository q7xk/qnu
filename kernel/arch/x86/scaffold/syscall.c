#include <qnu/types.h>
/* QNU x86 syscall scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_x86_syscall_init(void){ return 0; }
int qnu_x86_syscall_supported(void){ return 0; }
const char *qnu_x86_syscall_name(void){ return "x86 syscall scaffold"; }
