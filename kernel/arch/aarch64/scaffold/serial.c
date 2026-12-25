// kernel/arch/aarch64/scaffold/serial.c: defines qnu_aarch64_serial_init, qnu_aarch64_serial_supported, qnu_aarch64_serial_name.
#include <qnu/types.h>
/* QNU aarch64 serial scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_serial_init(void){ return 0; }
int qnu_aarch64_serial_supported(void){ return 0; }
const char *qnu_aarch64_serial_name(void){ return "aarch64 serial scaffold"; }
