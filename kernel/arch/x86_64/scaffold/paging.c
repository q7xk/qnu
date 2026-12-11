#include <qnu/types.h>
/* QNU x86_64 paging scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_x86_64_paging_init(void){ return 0; }
int qnu_x86_64_paging_supported(void){ return 0; }
const char *qnu_x86_64_paging_name(void){ return "x86_64 paging scaffold"; }
