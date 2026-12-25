// kernel/arch/arm/scaffold/smp.c: QNU smp source module.
#include <qnu/types.h>
/* QNU arm smp scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_smp_init(void){ return 0; }
int qnu_arm_smp_supported(void){ return 0; }
const char *qnu_arm_smp_name(void){ return "arm smp scaffold"; }
