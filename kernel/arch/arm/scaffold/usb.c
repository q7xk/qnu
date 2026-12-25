// kernel/arch/arm/scaffold/usb.c: QNU usb source module.
#include <qnu/types.h>
/* QNU arm usb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_usb_init(void){ return 0; }
int qnu_arm_usb_supported(void){ return 0; }
const char *qnu_arm_usb_name(void){ return "arm usb scaffold"; }
