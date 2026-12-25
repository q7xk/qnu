// kernel/arch/arm/scaffold/dma.c: QNU dma source module.
#include <qnu/types.h>
/* QNU arm dma scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_dma_init(void){ return 0; }
int qnu_arm_dma_supported(void){ return 0; }
const char *qnu_arm_dma_name(void){ return "arm dma scaffold"; }
