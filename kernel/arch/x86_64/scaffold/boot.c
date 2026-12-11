#include <qnu/types.h>
/* QNU x86_64 boot scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_x86_64_boot_init(void){ return 0; }
int qnu_x86_64_boot_supported(void){ return 0; }
const char *qnu_x86_64_boot_name(void){ return "x86_64 boot scaffold"; }
