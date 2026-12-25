// kernel/arch/riscv/scaffold/clk.c: QNU clk source module.
#include <qnu/types.h>
/* QNU riscv clk scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_clk_init(void){ return 0; }
int qnu_riscv_clk_supported(void){ return 0; }
const char *qnu_riscv_clk_name(void){ return "riscv clk scaffold"; }
