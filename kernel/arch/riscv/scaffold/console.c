// kernel/arch/riscv/scaffold/console.c: QNU console source module.
#include <qnu/types.h>
/* QNU riscv console scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_console_init(void){ return 0; }
int qnu_riscv_console_supported(void){ return 0; }
const char *qnu_riscv_console_name(void){ return "riscv console scaffold"; }
