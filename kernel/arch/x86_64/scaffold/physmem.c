#include <qnu/types.h>
/* QNU x86_64 physmem scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_x86_64_physmem_init(void){ return 0; }
int qnu_x86_64_physmem_supported(void){ return 0; }
const char *qnu_x86_64_physmem_name(void){ return "x86_64 physmem scaffold"; }
