// kernel/arch/arm/scaffold/context.c: QNU context source module.
#include <qnu/types.h>
/* QNU arm context scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_context_init(void){ return 0; }
int qnu_arm_context_supported(void){ return 0; }
const char *qnu_arm_context_name(void){ return "arm context scaffold"; }
