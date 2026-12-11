#include <qnu/types.h>
/* QNU riscv uart scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_uart_init(void){ return 0; }
int qnu_riscv_uart_supported(void){ return 0; }
const char *qnu_riscv_uart_name(void){ return "riscv uart scaffold"; }
