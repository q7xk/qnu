// kernel/arch/arm64/scaffold/hal.c: QNU hal source module.
#include <qnu/types.h>
/* QNU arm64 hal scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_hal_init(void){ return 0; }
int qnu_arm64_hal_supported(void){ return 0; }
const char *qnu_arm64_hal_name(void){ return "arm64 hal scaffold"; }
