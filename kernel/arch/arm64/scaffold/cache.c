// kernel/arch/arm64/scaffold/cache.c: QNU cache source module.
#include <qnu/types.h>
/* QNU arm64 cache scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_cache_init(void){ return 0; }
int qnu_arm64_cache_supported(void){ return 0; }
const char *qnu_arm64_cache_name(void){ return "arm64 cache scaffold"; }
