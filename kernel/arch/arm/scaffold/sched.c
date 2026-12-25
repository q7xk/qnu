// kernel/arch/arm/scaffold/sched.c: QNU sched source module.
#include <qnu/types.h>
/* QNU arm sched scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_sched_init(void){ return 0; }
int qnu_arm_sched_supported(void){ return 0; }
const char *qnu_arm_sched_name(void){ return "arm sched scaffold"; }
