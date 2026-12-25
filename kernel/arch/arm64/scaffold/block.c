// kernel/arch/arm64/scaffold/block.c: QNU block source module.
#include <qnu/types.h>
/* QNU arm64 block scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_block_init(void){ return 0; }
int qnu_arm64_block_supported(void){ return 0; }
const char *qnu_arm64_block_name(void){ return "arm64 block scaffold"; }
