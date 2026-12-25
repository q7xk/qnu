// kernel/arch/arm64/scaffold/console.c: QNU console source module.
#include <qnu/types.h>
/* QNU arm64 console scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_console_init(void){ return 0; }
int qnu_arm64_console_supported(void){ return 0; }
const char *qnu_arm64_console_name(void){ return "arm64 console scaffold"; }
