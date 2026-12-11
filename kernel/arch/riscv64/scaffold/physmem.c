#include <qnu/types.h>
/* QNU riscv64 physmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_physmem_init(void){ return 0; }
int qnu_riscv64_physmem_supported(void){ return 0; }
const char *qnu_riscv64_physmem_name(void){ return "riscv64 physmem scaffold"; }
