#include <qnu/types.h>
/* QNU riscv interrupts scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_interrupts_init(void){ return 0; }
int qnu_riscv_interrupts_supported(void){ return 0; }
const char *qnu_riscv_interrupts_name(void){ return "riscv interrupts scaffold"; }
