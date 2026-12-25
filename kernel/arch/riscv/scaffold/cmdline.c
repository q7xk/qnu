// kernel/arch/riscv/scaffold/cmdline.c: QNU cmdline source module.
#include <qnu/types.h>
/* QNU riscv cmdline scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_cmdline_init(void){ return 0; }
int qnu_riscv_cmdline_supported(void){ return 0; }
const char *qnu_riscv_cmdline_name(void){ return "riscv cmdline scaffold"; }
