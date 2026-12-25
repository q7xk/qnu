// kernel/arch/aarch64/scaffold/tlb.c: defines qnu_aarch64_tlb_init, qnu_aarch64_tlb_supported, qnu_aarch64_tlb_name.
#include <qnu/types.h>
/* QNU aarch64 tlb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_tlb_init(void){ return 0; }
int qnu_aarch64_tlb_supported(void){ return 0; }
const char *qnu_aarch64_tlb_name(void){ return "aarch64 tlb scaffold"; }
