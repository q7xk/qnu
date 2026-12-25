// kernel/arch/arm64/scaffold/reset.c: QNU reset source module.
#include <qnu/types.h>
/* QNU arm64 reset scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_reset_init(void){ return 0; }
int qnu_arm64_reset_supported(void){ return 0; }
const char *qnu_arm64_reset_name(void){ return "arm64 reset scaffold"; }
