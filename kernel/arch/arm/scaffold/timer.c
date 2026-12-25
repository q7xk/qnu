// kernel/arch/arm/scaffold/timer.c: QNU timer source module.
#include <qnu/types.h>
/* QNU arm timer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_timer_init(void){ return 0; }
int qnu_arm_timer_supported(void){ return 0; }
const char *qnu_arm_timer_name(void){ return "arm timer scaffold"; }
