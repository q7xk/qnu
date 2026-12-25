// kernel/arch/aarch64/scaffold/context.c: defines qnu_aarch64_context_init, qnu_aarch64_context_supported, qnu_aarch64_context_name.
#include <qnu/types.h>
/* QNU aarch64 context scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_context_init(void){ return 0; }
int qnu_aarch64_context_supported(void){ return 0; }
const char *qnu_aarch64_context_name(void){ return "aarch64 context scaffold"; }
