// kernel/arch/arm64/scaffold/exceptions.c: QNU exceptions source module.
#include <qnu/types.h>
/* QNU arm64 exceptions scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_exceptions_init(void){ return 0; }
int qnu_arm64_exceptions_supported(void){ return 0; }
const char *qnu_arm64_exceptions_name(void){ return "arm64 exceptions scaffold"; }
