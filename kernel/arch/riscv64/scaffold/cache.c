#include <qnu/types.h>
/* QNU riscv64 cache scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_cache_init(void){ return 0; }
int qnu_riscv64_cache_supported(void){ return 0; }
const char *qnu_riscv64_cache_name(void){ return "riscv64 cache scaffold"; }
