// kernel/arch/arm/scaffold/block.c: QNU block source module.
#include <qnu/types.h>
/* QNU arm block scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_block_init(void){ return 0; }
int qnu_arm_block_supported(void){ return 0; }
const char *qnu_arm_block_name(void){ return "arm block scaffold"; }
