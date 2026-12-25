// kernel/arch/arm64/scaffold/physmem.c: QNU physmem source module.
#include <qnu/types.h>
/* QNU arm64 physmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_physmem_init(void){ return 0; }
int qnu_arm64_physmem_supported(void){ return 0; }
const char *qnu_arm64_physmem_name(void){ return "arm64 physmem scaffold"; }
