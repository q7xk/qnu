// kernel/arch/arm64/scaffold/power.c: QNU power source module.
#include <qnu/types.h>
/* QNU arm64 power scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_power_init(void){ return 0; }
int qnu_arm64_power_supported(void){ return 0; }
const char *qnu_arm64_power_name(void){ return "arm64 power scaffold"; }
