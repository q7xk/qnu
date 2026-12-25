// kernel/arch/arm/scaffold/tlb.c: QNU tlb source module.
#include <qnu/types.h>
/* QNU arm tlb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_tlb_init(void){ return 0; }
int qnu_arm_tlb_supported(void){ return 0; }
const char *qnu_arm_tlb_name(void){ return "arm tlb scaffold"; }
