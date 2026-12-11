#include <qnu/types.h>
/* QNU x86 watchdog scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_x86_watchdog_init(void){ return 0; }
int qnu_x86_watchdog_supported(void){ return 0; }
const char *qnu_x86_watchdog_name(void){ return "x86 watchdog scaffold"; }
