// kernel/arch/aarch64/scaffold/boot.c: defines qnu_aarch64_boot_init, qnu_aarch64_boot_supported, qnu_aarch64_boot_name.
#include <qnu/types.h>
/* QNU aarch64 boot scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_boot_init(void){ return 0; }
int qnu_aarch64_boot_supported(void){ return 0; }
const char *qnu_aarch64_boot_name(void){ return "aarch64 boot scaffold"; }
