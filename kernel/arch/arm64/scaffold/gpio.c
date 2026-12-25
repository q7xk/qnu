// kernel/arch/arm64/scaffold/gpio.c: QNU gpio source module.
#include <qnu/types.h>
/* QNU arm64 gpio scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_gpio_init(void){ return 0; }
int qnu_arm64_gpio_supported(void){ return 0; }
const char *qnu_arm64_gpio_name(void){ return "arm64 gpio scaffold"; }
