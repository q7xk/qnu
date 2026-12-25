// kernel/arch/aarch64/scaffold/paging.c: defines qnu_aarch64_paging_init, qnu_aarch64_paging_supported, qnu_aarch64_paging_name.
#include <qnu/types.h>
/* QNU aarch64 paging scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_paging_init(void){ return 0; }
int qnu_aarch64_paging_supported(void){ return 0; }
const char *qnu_aarch64_paging_name(void){ return "aarch64 paging scaffold"; }
