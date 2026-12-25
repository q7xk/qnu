// kernel/arch/aarch64/scaffold/gpio.c: defines qnu_aarch64_gpio_init, qnu_aarch64_gpio_supported, qnu_aarch64_gpio_name.
#include <qnu/types.h>
/* QNU aarch64 gpio scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_gpio_init(void){ return 0; }
int qnu_aarch64_gpio_supported(void){ return 0; }
const char *qnu_aarch64_gpio_name(void){ return "aarch64 gpio scaffold"; }
