#include <qnu/types.h>
/* QNU riscv64 paging scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_paging_init(void){ return 0; }
int qnu_riscv64_paging_supported(void){ return 0; }
const char *qnu_riscv64_paging_name(void){ return "riscv64 paging scaffold"; }
