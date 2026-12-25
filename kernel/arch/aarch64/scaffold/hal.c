// kernel/arch/aarch64/scaffold/hal.c: defines qnu_aarch64_hal_init, qnu_aarch64_hal_supported, qnu_aarch64_hal_name.
#include <qnu/types.h>
/* QNU aarch64 hal scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_hal_init(void){ return 0; }
int qnu_aarch64_hal_supported(void){ return 0; }
const char *qnu_aarch64_hal_name(void){ return "aarch64 hal scaffold"; }
