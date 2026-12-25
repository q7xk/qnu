// kernel/arch/aarch64/scaffold/console.c: defines qnu_aarch64_console_init, qnu_aarch64_console_supported, qnu_aarch64_console_name.
#include <qnu/types.h>
/* QNU aarch64 console scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_console_init(void){ return 0; }
int qnu_aarch64_console_supported(void){ return 0; }
const char *qnu_aarch64_console_name(void){ return "aarch64 console scaffold"; }
