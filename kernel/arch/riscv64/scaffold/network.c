#include <qnu/types.h>
/* QNU riscv64 network scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv64_network_init(void){ return 0; }
int qnu_riscv64_network_supported(void){ return 0; }
const char *qnu_riscv64_network_name(void){ return "riscv64 network scaffold"; }
