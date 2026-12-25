// kernel/arch/arm64/scaffold/network.c: QNU network source module.
#include <qnu/types.h>
/* QNU arm64 network scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_network_init(void){ return 0; }
int qnu_arm64_network_supported(void){ return 0; }
const char *qnu_arm64_network_name(void){ return "arm64 network scaffold"; }
