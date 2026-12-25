// kernel/arch/arm64/scaffold/rng.c: QNU rng source module.
#include <qnu/types.h>
/* QNU arm64 rng scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_rng_init(void){ return 0; }
int qnu_arm64_rng_supported(void){ return 0; }
const char *qnu_arm64_rng_name(void){ return "arm64 rng scaffold"; }
