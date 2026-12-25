// kernel/arch/arm64/scaffold/rtc.c: QNU rtc source module.
#include <qnu/types.h>
/* QNU arm64 rtc scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_rtc_init(void){ return 0; }
int qnu_arm64_rtc_supported(void){ return 0; }
const char *qnu_arm64_rtc_name(void){ return "arm64 rtc scaffold"; }
