// kernel/arch/riscv/scaffold/boot.c: QNU boot source module.
#include <qnu/types.h>
/* QNU riscv boot scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_boot_init(void){ return 0; }
int qnu_riscv_boot_supported(void){ return 0; }
const char *qnu_riscv_boot_name(void){ return "riscv boot scaffold"; }
