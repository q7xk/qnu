// kernel/arch/riscv/scaffold/acpi.c: QNU acpi source module.
#include <qnu/types.h>
/* QNU riscv acpi scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_acpi_init(void){ return 0; }
int qnu_riscv_acpi_supported(void){ return 0; }
const char *qnu_riscv_acpi_name(void){ return "riscv acpi scaffold"; }
