// kernel/arch/arm64/scaffold/acpi.c: QNU acpi source module.
#include <qnu/types.h>
/* QNU arm64 acpi scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_acpi_init(void){ return 0; }
int qnu_arm64_acpi_supported(void){ return 0; }
const char *qnu_arm64_acpi_name(void){ return "arm64 acpi scaffold"; }
