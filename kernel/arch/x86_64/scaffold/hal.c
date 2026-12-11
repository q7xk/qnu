#include <qnu/types.h>
/* QNU x86_64 hal scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_x86_64_hal_init(void){ return 0; }
int qnu_x86_64_hal_supported(void){ return 0; }
const char *qnu_x86_64_hal_name(void){ return "x86_64 hal scaffold"; }
