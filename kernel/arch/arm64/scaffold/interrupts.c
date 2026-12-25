// kernel/arch/arm64/scaffold/interrupts.c: QNU interrupts source module.
#include <qnu/types.h>
/* QNU arm64 interrupts scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_interrupts_init(void){ return 0; }
int qnu_arm64_interrupts_supported(void){ return 0; }
const char *qnu_arm64_interrupts_name(void){ return "arm64 interrupts scaffold"; }
