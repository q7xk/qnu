// kernel/arch/arm64/scaffold/sched.c: QNU sched source module.
#include <qnu/types.h>
/* QNU arm64 sched scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_sched_init(void){ return 0; }
int qnu_arm64_sched_supported(void){ return 0; }
const char *qnu_arm64_sched_name(void){ return "arm64 sched scaffold"; }
