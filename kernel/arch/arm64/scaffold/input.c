// kernel/arch/arm64/scaffold/input.c: QNU input source module.
#include <qnu/types.h>
/* QNU arm64 input scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_input_init(void){ return 0; }
int qnu_arm64_input_supported(void){ return 0; }
const char *qnu_arm64_input_name(void){ return "arm64 input scaffold"; }
