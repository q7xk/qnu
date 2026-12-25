// kernel/arch/aarch64/scaffold/mmu.c: defines qnu_aarch64_mmu_init, qnu_aarch64_mmu_supported, qnu_aarch64_mmu_name.
#include <qnu/types.h>
/* QNU aarch64 mmu scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_mmu_init(void){ return 0; }
int qnu_aarch64_mmu_supported(void){ return 0; }
const char *qnu_aarch64_mmu_name(void){ return "aarch64 mmu scaffold"; }
