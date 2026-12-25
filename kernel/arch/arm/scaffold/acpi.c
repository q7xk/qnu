// kernel/arch/arm/scaffold/acpi.c: QNU acpi source module.
#include <qnu/types.h>
/* QNU arm acpi scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_acpi_init(void){ return 0; }
int qnu_arm_acpi_supported(void){ return 0; }
const char *qnu_arm_acpi_name(void){ return "arm acpi scaffold"; }
