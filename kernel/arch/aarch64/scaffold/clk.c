// kernel/arch/aarch64/scaffold/clk.c: defines qnu_aarch64_clk_init, qnu_aarch64_clk_supported, qnu_aarch64_clk_name.
#include <qnu/types.h>
/* QNU aarch64 clk scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_clk_init(void){ return 0; }
int qnu_aarch64_clk_supported(void){ return 0; }
const char *qnu_aarch64_clk_name(void){ return "aarch64 clk scaffold"; }
