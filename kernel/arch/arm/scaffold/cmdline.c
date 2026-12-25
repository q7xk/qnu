// kernel/arch/arm/scaffold/cmdline.c: QNU cmdline source module.
#include <qnu/types.h>
/* QNU arm cmdline scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_cmdline_init(void){ return 0; }
int qnu_arm_cmdline_supported(void){ return 0; }
const char *qnu_arm_cmdline_name(void){ return "arm cmdline scaffold"; }
