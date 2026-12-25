// kernel/arch/riscv/scaffold/cache.c: QNU cache source module.
#include <qnu/types.h>
/* QNU riscv cache scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_cache_init(void){ return 0; }
int qnu_riscv_cache_supported(void){ return 0; }
const char *qnu_riscv_cache_name(void){ return "riscv cache scaffold"; }
