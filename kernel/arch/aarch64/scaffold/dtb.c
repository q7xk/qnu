// kernel/arch/aarch64/scaffold/dtb.c: defines qnu_aarch64_dtb_init, qnu_aarch64_dtb_supported, qnu_aarch64_dtb_name.
#include <qnu/types.h>
/* QNU aarch64 dtb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_dtb_init(void){ return 0; }
int qnu_aarch64_dtb_supported(void){ return 0; }
const char *qnu_aarch64_dtb_name(void){ return "aarch64 dtb scaffold"; }
