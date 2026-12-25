// kernel/arch/arm/scaffold/paging.c: QNU paging source module.
#include <qnu/types.h>
/* QNU arm paging scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_paging_init(void){ return 0; }
int qnu_arm_paging_supported(void){ return 0; }
const char *qnu_arm_paging_name(void){ return "arm paging scaffold"; }
