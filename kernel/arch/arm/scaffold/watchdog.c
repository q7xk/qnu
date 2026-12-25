// kernel/arch/arm/scaffold/watchdog.c: QNU watchdog source module.
#include <qnu/types.h>
/* QNU arm watchdog scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_watchdog_init(void){ return 0; }
int qnu_arm_watchdog_supported(void){ return 0; }
const char *qnu_arm_watchdog_name(void){ return "arm watchdog scaffold"; }
