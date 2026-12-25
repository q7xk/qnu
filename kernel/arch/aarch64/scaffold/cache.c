// kernel/arch/aarch64/scaffold/cache.c: defines qnu_aarch64_cache_init, qnu_aarch64_cache_supported, qnu_aarch64_cache_name.
#include <qnu/types.h>
/* QNU aarch64 cache scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_cache_init(void){ return 0; }
int qnu_aarch64_cache_supported(void){ return 0; }
const char *qnu_aarch64_cache_name(void){ return "aarch64 cache scaffold"; }
