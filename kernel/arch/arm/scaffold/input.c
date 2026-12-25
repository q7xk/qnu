// kernel/arch/arm/scaffold/input.c: QNU input source module.
#include <qnu/types.h>
/* QNU arm input scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_input_init(void){ return 0; }
int qnu_arm_input_supported(void){ return 0; }
const char *qnu_arm_input_name(void){ return "arm input scaffold"; }
