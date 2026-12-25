// kernel/arch/arm64/scaffold/mmu.c: QNU mmu source module.
#include <qnu/types.h>
/* QNU arm64 mmu scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_mmu_init(void){ return 0; }
int qnu_arm64_mmu_supported(void){ return 0; }
const char *qnu_arm64_mmu_name(void){ return "arm64 mmu scaffold"; }
