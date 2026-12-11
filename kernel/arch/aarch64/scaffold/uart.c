#include <qnu/types.h>
/* QNU aarch64 uart scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_uart_init(void){ return 0; }
int qnu_aarch64_uart_supported(void){ return 0; }
const char *qnu_aarch64_uart_name(void){ return "aarch64 uart scaffold"; }
