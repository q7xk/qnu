// kernel/arch/aarch64/scaffold/input.c: defines qnu_aarch64_input_init, qnu_aarch64_input_supported, qnu_aarch64_input_name.
#include <qnu/types.h>
/* QNU aarch64 input scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_input_init(void){ return 0; }
int qnu_aarch64_input_supported(void){ return 0; }
const char *qnu_aarch64_input_name(void){ return "aarch64 input scaffold"; }
