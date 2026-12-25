// kernel/arch/aarch64/scaffold/dma.c: defines qnu_aarch64_dma_init, qnu_aarch64_dma_supported, qnu_aarch64_dma_name.
#include <qnu/types.h>
/* QNU aarch64 dma scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_dma_init(void){ return 0; }
int qnu_aarch64_dma_supported(void){ return 0; }
const char *qnu_aarch64_dma_name(void){ return "aarch64 dma scaffold"; }
