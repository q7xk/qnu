// kernel/arch/arm/scaffold/clk.c: QNU clk source module.
#include <qnu/types.h>
/* QNU arm clk scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_clk_init(void){ return 0; }
int qnu_arm_clk_supported(void){ return 0; }
const char *qnu_arm_clk_name(void){ return "arm clk scaffold"; }
