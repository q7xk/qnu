// kernel/arch/aarch64/scaffold/slab.c: defines qnu_aarch64_slab_init, qnu_aarch64_slab_supported, qnu_aarch64_slab_name.
#include <qnu/types.h>
/* QNU aarch64 slab scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_slab_init(void){ return 0; }
int qnu_aarch64_slab_supported(void){ return 0; }
const char *qnu_aarch64_slab_name(void){ return "aarch64 slab scaffold"; }
