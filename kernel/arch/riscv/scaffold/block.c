// kernel/arch/riscv/scaffold/block.c: QNU block source module.
#include <qnu/types.h>
/* QNU riscv block scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_block_init(void){ return 0; }
int qnu_riscv_block_supported(void){ return 0; }
const char *qnu_riscv_block_name(void){ return "riscv block scaffold"; }
