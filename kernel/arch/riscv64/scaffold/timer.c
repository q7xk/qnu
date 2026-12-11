#include <qnu/types.h>
/* QNU riscv64 timer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_timer_init(void){ return 0; }
int qnu_riscv64_timer_supported(void){ return 0; }
const char *qnu_riscv64_timer_name(void){ return "riscv64 timer scaffold"; }
