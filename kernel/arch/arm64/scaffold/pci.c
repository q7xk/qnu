// kernel/arch/arm64/scaffold/pci.c: QNU pci source module.
#include <qnu/types.h>
/* QNU arm64 pci scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_pci_init(void){ return 0; }
int qnu_arm64_pci_supported(void){ return 0; }
const char *qnu_arm64_pci_name(void){ return "arm64 pci scaffold"; }
