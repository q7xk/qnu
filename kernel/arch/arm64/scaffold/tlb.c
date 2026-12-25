// kernel/arch/arm64/scaffold/tlb.c: QNU tlb source module.
#include <qnu/types.h>
/* QNU arm64 tlb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_tlb_init(void){ return 0; }
int qnu_arm64_tlb_supported(void){ return 0; }
const char *qnu_arm64_tlb_name(void){ return "arm64 tlb scaffold"; }
