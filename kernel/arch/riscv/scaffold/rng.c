#include <qnu/types.h>
/* QNU riscv rng scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_rng_init(void){ return 0; }
int qnu_riscv_rng_supported(void){ return 0; }
const char *qnu_riscv_rng_name(void){ return "riscv rng scaffold"; }
