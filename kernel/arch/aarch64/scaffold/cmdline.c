// kernel/arch/aarch64/scaffold/cmdline.c: defines qnu_aarch64_cmdline_init, qnu_aarch64_cmdline_supported, qnu_aarch64_cmdline_name.
#include <qnu/types.h>
/* QNU aarch64 cmdline scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_cmdline_init(void){ return 0; }
int qnu_aarch64_cmdline_supported(void){ return 0; }
const char *qnu_aarch64_cmdline_name(void){ return "aarch64 cmdline scaffold"; }
