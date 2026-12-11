#include <qnu/types.h>
/* QNU riscv paging scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_paging_init(void){ return 0; }
int qnu_riscv_paging_supported(void){ return 0; }
const char *qnu_riscv_paging_name(void){ return "riscv paging scaffold"; }
