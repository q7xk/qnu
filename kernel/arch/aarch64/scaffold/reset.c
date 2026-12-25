// kernel/arch/aarch64/scaffold/reset.c: defines qnu_aarch64_reset_init, qnu_aarch64_reset_supported, qnu_aarch64_reset_name.
#include <qnu/types.h>
/* QNU aarch64 reset scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_reset_init(void){ return 0; }
int qnu_aarch64_reset_supported(void){ return 0; }
const char *qnu_aarch64_reset_name(void){ return "aarch64 reset scaffold"; }
