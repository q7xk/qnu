// kernel/arch/arm/scaffold/gpio.c: QNU gpio source module.
#include <qnu/types.h>
/* QNU arm gpio scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_gpio_init(void){ return 0; }
int qnu_arm_gpio_supported(void){ return 0; }
const char *qnu_arm_gpio_name(void){ return "arm gpio scaffold"; }
