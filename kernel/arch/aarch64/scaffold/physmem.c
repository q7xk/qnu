// kernel/arch/aarch64/scaffold/physmem.c: defines qnu_aarch64_physmem_init, qnu_aarch64_physmem_supported, qnu_aarch64_physmem_name.
#include <qnu/types.h>
/* QNU aarch64 physmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_physmem_init(void){ return 0; }
int qnu_aarch64_physmem_supported(void){ return 0; }
const char *qnu_aarch64_physmem_name(void){ return "aarch64 physmem scaffold"; }
