// kernel/arch/aarch64/scaffold/power.c: defines qnu_aarch64_power_init, qnu_aarch64_power_supported, qnu_aarch64_power_name.
#include <qnu/types.h>
/* QNU aarch64 power scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_power_init(void){ return 0; }
int qnu_aarch64_power_supported(void){ return 0; }
const char *qnu_aarch64_power_name(void){ return "aarch64 power scaffold"; }
