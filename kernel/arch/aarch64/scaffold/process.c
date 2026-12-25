// kernel/arch/aarch64/scaffold/process.c: defines qnu_aarch64_process_init, qnu_aarch64_process_supported, qnu_aarch64_process_name.
#include <qnu/types.h>
/* QNU aarch64 process scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_process_init(void){ return 0; }
int qnu_aarch64_process_supported(void){ return 0; }
const char *qnu_aarch64_process_name(void){ return "aarch64 process scaffold"; }
