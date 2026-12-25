// kernel/arch/arm/scaffold/interrupts.c: QNU interrupts source module.
#include <qnu/types.h>
/* QNU arm interrupts scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_interrupts_init(void){ return 0; }
int qnu_arm_interrupts_supported(void){ return 0; }
const char *qnu_arm_interrupts_name(void){ return "arm interrupts scaffold"; }
