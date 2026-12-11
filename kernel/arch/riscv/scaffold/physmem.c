#include <qnu/types.h>
/* QNU riscv physmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_physmem_init(void){ return 0; }
int qnu_riscv_physmem_supported(void){ return 0; }
const char *qnu_riscv_physmem_name(void){ return "riscv physmem scaffold"; }
