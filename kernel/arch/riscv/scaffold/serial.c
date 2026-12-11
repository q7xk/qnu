#include <qnu/types.h>
/* QNU riscv serial scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_serial_init(void){ return 0; }
int qnu_riscv_serial_supported(void){ return 0; }
const char *qnu_riscv_serial_name(void){ return "riscv serial scaffold"; }
