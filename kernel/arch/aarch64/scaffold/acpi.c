// kernel/arch/aarch64/scaffold/acpi.c: defines qnu_aarch64_acpi_init, qnu_aarch64_acpi_supported, qnu_aarch64_acpi_name.
#include <qnu/types.h>
/* QNU aarch64 acpi scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_acpi_init(void){ return 0; }
int qnu_aarch64_acpi_supported(void){ return 0; }
const char *qnu_aarch64_acpi_name(void){ return "aarch64 acpi scaffold"; }
