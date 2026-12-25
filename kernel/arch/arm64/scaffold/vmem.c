// kernel/arch/arm64/scaffold/vmem.c: QNU vmem source module.
#include <qnu/types.h>
/* QNU arm64 vmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_vmem_init(void){ return 0; }
int qnu_arm64_vmem_supported(void){ return 0; }
const char *qnu_arm64_vmem_name(void){ return "arm64 vmem scaffold"; }
