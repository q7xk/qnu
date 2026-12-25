// kernel/arch/arm/scaffold/slab.c: QNU slab source module.
#include <qnu/types.h>
/* QNU arm slab scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_slab_init(void){ return 0; }
int qnu_arm_slab_supported(void){ return 0; }
const char *qnu_arm_slab_name(void){ return "arm slab scaffold"; }
