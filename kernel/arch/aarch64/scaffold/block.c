// kernel/arch/aarch64/scaffold/block.c: defines qnu_aarch64_block_init, qnu_aarch64_block_supported, qnu_aarch64_block_name.
#include <qnu/types.h>
/* QNU aarch64 block scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_block_init(void){ return 0; }
int qnu_aarch64_block_supported(void){ return 0; }
const char *qnu_aarch64_block_name(void){ return "aarch64 block scaffold"; }
