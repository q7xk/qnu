// kernel/arch/arm/scaffold/rtc.c: QNU rtc source module.
#include <qnu/types.h>
/* QNU arm rtc scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_rtc_init(void){ return 0; }
int qnu_arm_rtc_supported(void){ return 0; }
const char *qnu_arm_rtc_name(void){ return "arm rtc scaffold"; }
