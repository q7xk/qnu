// kernel/arch/aarch64/scaffold/drivers.c: defines qnu_aarch64_drivers_init, qnu_aarch64_drivers_supported, qnu_aarch64_drivers_name.
#include <qnu/types.h>
/* QNU aarch64 drivers scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_drivers_init(void){ return 0; }
int qnu_aarch64_drivers_supported(void){ return 0; }
const char *qnu_aarch64_drivers_name(void){ return "aarch64 drivers scaffold"; }
