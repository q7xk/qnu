// kernel/arch/arm/scaffold/reset.c: QNU reset source module.
#include <qnu/types.h>
/* QNU arm reset scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_reset_init(void){ return 0; }
int qnu_arm_reset_supported(void){ return 0; }
const char *qnu_arm_reset_name(void){ return "arm reset scaffold"; }
