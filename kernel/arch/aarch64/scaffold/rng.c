// kernel/arch/aarch64/scaffold/rng.c: defines qnu_aarch64_rng_init, qnu_aarch64_rng_supported, qnu_aarch64_rng_name.
#include <qnu/types.h>
/* QNU aarch64 rng scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_rng_init(void){ return 0; }
int qnu_aarch64_rng_supported(void){ return 0; }
const char *qnu_aarch64_rng_name(void){ return "aarch64 rng scaffold"; }
