#include <qnu/types.h>
/* QNU riscv64 exceptions scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_exceptions_init(void){ return 0; }
int qnu_riscv64_exceptions_supported(void){ return 0; }
const char *qnu_riscv64_exceptions_name(void){ return "riscv64 exceptions scaffold"; }
