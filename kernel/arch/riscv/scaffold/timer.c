#include <qnu/types.h>
/* QNU riscv timer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_timer_init(void){ return 0; }
int qnu_riscv_timer_supported(void){ return 0; }
const char *qnu_riscv_timer_name(void){ return "riscv timer scaffold"; }
