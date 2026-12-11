#include <qnu/types.h>
/* QNU riscv gpio scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_gpio_init(void){ return 0; }
int qnu_riscv_gpio_supported(void){ return 0; }
const char *qnu_riscv_gpio_name(void){ return "riscv gpio scaffold"; }
