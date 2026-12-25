// kernel/arch/arm/scaffold/serial.c: QNU serial source module.
#include <qnu/types.h>
/* QNU arm serial scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_serial_init(void){ return 0; }
int qnu_arm_serial_supported(void){ return 0; }
const char *qnu_arm_serial_name(void){ return "arm serial scaffold"; }
