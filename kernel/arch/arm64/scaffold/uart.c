// kernel/arch/arm64/scaffold/uart.c: QNU uart source module.
#include <qnu/types.h>
/* QNU arm64 uart scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_uart_init(void){ return 0; }
int qnu_arm64_uart_supported(void){ return 0; }
const char *qnu_arm64_uart_name(void){ return "arm64 uart scaffold"; }
