#include <qnu/types.h>
/* QNU riscv mmu scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_mmu_init(void){ return 0; }
int qnu_riscv_mmu_supported(void){ return 0; }
const char *qnu_riscv_mmu_name(void){ return "riscv mmu scaffold"; }
