// kernel/arch/aarch64/scaffold/interrupts.c: defines qnu_aarch64_interrupts_init, qnu_aarch64_interrupts_supported, qnu_aarch64_interrupts_name.
#include <qnu/types.h>
/* QNU aarch64 interrupts scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_interrupts_init(void){ return 0; }
int qnu_aarch64_interrupts_supported(void){ return 0; }
const char *qnu_aarch64_interrupts_name(void){ return "aarch64 interrupts scaffold"; }
