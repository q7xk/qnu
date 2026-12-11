#include <qnu/types.h>
/* QNU riscv process scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_process_init(void){ return 0; }
int qnu_riscv_process_supported(void){ return 0; }
const char *qnu_riscv_process_name(void){ return "riscv process scaffold"; }
