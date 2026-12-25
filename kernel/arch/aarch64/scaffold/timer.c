// kernel/arch/aarch64/scaffold/timer.c: defines qnu_aarch64_timer_init, qnu_aarch64_timer_supported, qnu_aarch64_timer_name.
#include <qnu/types.h>
/* QNU aarch64 timer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_timer_init(void){ return 0; }
int qnu_aarch64_timer_supported(void){ return 0; }
const char *qnu_aarch64_timer_name(void){ return "aarch64 timer scaffold"; }
