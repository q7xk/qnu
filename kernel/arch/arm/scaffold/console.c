// kernel/arch/arm/scaffold/console.c: QNU console source module.
#include <qnu/types.h>
/* QNU arm console scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_console_init(void){ return 0; }
int qnu_arm_console_supported(void){ return 0; }
const char *qnu_arm_console_name(void){ return "arm console scaffold"; }
