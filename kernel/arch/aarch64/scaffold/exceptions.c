// kernel/arch/aarch64/scaffold/exceptions.c: defines qnu_aarch64_exceptions_init, qnu_aarch64_exceptions_supported, qnu_aarch64_exceptions_name.
#include <qnu/types.h>
/* QNU aarch64 exceptions scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_exceptions_init(void){ return 0; }
int qnu_aarch64_exceptions_supported(void){ return 0; }
const char *qnu_aarch64_exceptions_name(void){ return "aarch64 exceptions scaffold"; }
