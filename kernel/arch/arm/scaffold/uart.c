// kernel/arch/arm/scaffold/uart.c: QNU uart source module.
#include <qnu/types.h>
/* QNU arm uart scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_uart_init(void){ return 0; }
int qnu_arm_uart_supported(void){ return 0; }
const char *qnu_arm_uart_name(void){ return "arm uart scaffold"; }
