// kernel/arch/aarch64/scaffold/vmem.c: defines qnu_aarch64_vmem_init, qnu_aarch64_vmem_supported, qnu_aarch64_vmem_name.
#include <qnu/types.h>
/* QNU aarch64 vmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_vmem_init(void){ return 0; }
int qnu_aarch64_vmem_supported(void){ return 0; }
const char *qnu_aarch64_vmem_name(void){ return "aarch64 vmem scaffold"; }
