#include <qnu/types.h>
/* QNU riscv tlb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_tlb_init(void){ return 0; }
int qnu_riscv_tlb_supported(void){ return 0; }
const char *qnu_riscv_tlb_name(void){ return "riscv tlb scaffold"; }
