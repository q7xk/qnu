// kernel/arch/arm/scaffold/cache.c: QNU cache source module.
#include <qnu/types.h>
/* QNU arm cache scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_cache_init(void){ return 0; }
int qnu_arm_cache_supported(void){ return 0; }
const char *qnu_arm_cache_name(void){ return "arm cache scaffold"; }
