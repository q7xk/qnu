// kernel/arch/arm64/scaffold/dtb.c: QNU dtb source module.
#include <qnu/types.h>
/* QNU arm64 dtb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_dtb_init(void){ return 0; }
int qnu_arm64_dtb_supported(void){ return 0; }
const char *qnu_arm64_dtb_name(void){ return "arm64 dtb scaffold"; }
