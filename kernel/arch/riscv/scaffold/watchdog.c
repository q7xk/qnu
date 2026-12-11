#include <qnu/types.h>
/* QNU riscv watchdog scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_watchdog_init(void){ return 0; }
int qnu_riscv_watchdog_supported(void){ return 0; }
const char *qnu_riscv_watchdog_name(void){ return "riscv watchdog scaffold"; }
