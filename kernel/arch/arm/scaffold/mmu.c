// kernel/arch/arm/scaffold/mmu.c: QNU mmu source module.
#include <qnu/types.h>
/* QNU arm mmu scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_mmu_init(void){ return 0; }
int qnu_arm_mmu_supported(void){ return 0; }
const char *qnu_arm_mmu_name(void){ return "arm mmu scaffold"; }
