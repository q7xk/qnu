// kernel/arch/arm/scaffold/physmem.c: QNU physmem source module.
#include <qnu/types.h>
/* QNU arm physmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_physmem_init(void){ return 0; }
int qnu_arm_physmem_supported(void){ return 0; }
const char *qnu_arm_physmem_name(void){ return "arm physmem scaffold"; }
