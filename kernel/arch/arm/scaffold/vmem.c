// kernel/arch/arm/scaffold/vmem.c: QNU vmem source module.
#include <qnu/types.h>
/* QNU arm vmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_vmem_init(void){ return 0; }
int qnu_arm_vmem_supported(void){ return 0; }
const char *qnu_arm_vmem_name(void){ return "arm vmem scaffold"; }
