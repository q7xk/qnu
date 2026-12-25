// kernel/arch/arm64/scaffold/boot.c: QNU boot source module.
#include <qnu/types.h>
/* QNU arm64 boot scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_boot_init(void){ return 0; }
int qnu_arm64_boot_supported(void){ return 0; }
const char *qnu_arm64_boot_name(void){ return "arm64 boot scaffold"; }
