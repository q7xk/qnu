// kernel/arch/aarch64/scaffold/usermode.c: defines qnu_aarch64_usermode_init, qnu_aarch64_usermode_supported, qnu_aarch64_usermode_name.
#include <qnu/types.h>
/* QNU aarch64 usermode scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_usermode_init(void){ return 0; }
int qnu_aarch64_usermode_supported(void){ return 0; }
const char *qnu_aarch64_usermode_name(void){ return "aarch64 usermode scaffold"; }
