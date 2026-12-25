// kernel/arch/arm/scaffold/power.c: QNU power source module.
#include <qnu/types.h>
/* QNU arm power scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_power_init(void){ return 0; }
int qnu_arm_power_supported(void){ return 0; }
const char *qnu_arm_power_name(void){ return "arm power scaffold"; }
