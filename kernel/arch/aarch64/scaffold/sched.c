// kernel/arch/aarch64/scaffold/sched.c: defines qnu_aarch64_sched_init, qnu_aarch64_sched_supported, qnu_aarch64_sched_name.
#include <qnu/types.h>
/* QNU aarch64 sched scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_sched_init(void){ return 0; }
int qnu_aarch64_sched_supported(void){ return 0; }
const char *qnu_aarch64_sched_name(void){ return "aarch64 sched scaffold"; }
