#include <qnu/types.h>
/* QNU riscv reset scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_reset_init(void){ return 0; }
int qnu_riscv_reset_supported(void){ return 0; }
const char *qnu_riscv_reset_name(void){ return "riscv reset scaffold"; }
