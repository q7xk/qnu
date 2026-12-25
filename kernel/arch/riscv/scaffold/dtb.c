// kernel/arch/riscv/scaffold/dtb.c: QNU dtb source module.
#include <qnu/types.h>
/* QNU riscv dtb scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_dtb_init(void){ return 0; }
int qnu_riscv_dtb_supported(void){ return 0; }
const char *qnu_riscv_dtb_name(void){ return "riscv dtb scaffold"; }
