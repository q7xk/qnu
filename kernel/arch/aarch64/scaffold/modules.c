// kernel/arch/aarch64/scaffold/modules.c: defines qnu_aarch64_modules_init, qnu_aarch64_modules_supported, qnu_aarch64_modules_name.
#include <qnu/types.h>
/* QNU aarch64 modules scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_modules_init(void){ return 0; }
int qnu_aarch64_modules_supported(void){ return 0; }
const char *qnu_aarch64_modules_name(void){ return "aarch64 modules scaffold"; }
