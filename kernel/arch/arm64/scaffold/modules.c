// kernel/arch/arm64/scaffold/modules.c: QNU modules source module.
#include <qnu/types.h>
/* QNU arm64 modules scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_modules_init(void){ return 0; }
int qnu_arm64_modules_supported(void){ return 0; }
const char *qnu_arm64_modules_name(void){ return "arm64 modules scaffold"; }
