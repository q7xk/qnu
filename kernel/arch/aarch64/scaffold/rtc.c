// kernel/arch/aarch64/scaffold/rtc.c: defines qnu_aarch64_rtc_init, qnu_aarch64_rtc_supported, qnu_aarch64_rtc_name.
#include <qnu/types.h>
/* QNU aarch64 rtc scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_rtc_init(void){ return 0; }
int qnu_aarch64_rtc_supported(void){ return 0; }
const char *qnu_aarch64_rtc_name(void){ return "aarch64 rtc scaffold"; }
