// kernel/arch/riscv/scaffold/context.c: QNU context source module.
#include <qnu/types.h>
/* QNU riscv context scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_context_init(void){ return 0; }
int qnu_riscv_context_supported(void){ return 0; }
const char *qnu_riscv_context_name(void){ return "riscv context scaffold"; }
