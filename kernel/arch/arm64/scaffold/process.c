// kernel/arch/arm64/scaffold/process.c: QNU process source module.
#include <qnu/types.h>
/* QNU arm64 process scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_process_init(void){ return 0; }
int qnu_arm64_process_supported(void){ return 0; }
const char *qnu_arm64_process_name(void){ return "arm64 process scaffold"; }
