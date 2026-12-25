// kernel/arch/riscv/scaffold/dma.c: QNU dma source module.
#include <qnu/types.h>
/* QNU riscv dma scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_dma_init(void){ return 0; }
int qnu_riscv_dma_supported(void){ return 0; }
const char *qnu_riscv_dma_name(void){ return "riscv dma scaffold"; }
