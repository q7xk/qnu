#include <qnu/types.h>
/* QNU riscv64 context scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_context_init(void){ return 0; }
int qnu_riscv64_context_supported(void){ return 0; }
const char *qnu_riscv64_context_name(void){ return "riscv64 context scaffold"; }
