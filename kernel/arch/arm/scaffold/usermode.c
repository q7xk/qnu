// kernel/arch/arm/scaffold/usermode.c: QNU usermode source module.
#include <qnu/types.h>
/* QNU arm usermode scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_usermode_init(void){ return 0; }
int qnu_arm_usermode_supported(void){ return 0; }
const char *qnu_arm_usermode_name(void){ return "arm usermode scaffold"; }
