// kernel/arch/arm64/scaffold/watchdog.c: QNU watchdog source module.
#include <qnu/types.h>
/* QNU arm64 watchdog scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_watchdog_init(void){ return 0; }
int qnu_arm64_watchdog_supported(void){ return 0; }
const char *qnu_arm64_watchdog_name(void){ return "arm64 watchdog scaffold"; }
