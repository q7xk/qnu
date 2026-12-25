// kernel/arch/arm/scaffold/rng.c: QNU rng source module.
#include <qnu/types.h>
/* QNU arm rng scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_rng_init(void){ return 0; }
int qnu_arm_rng_supported(void){ return 0; }
const char *qnu_arm_rng_name(void){ return "arm rng scaffold"; }
