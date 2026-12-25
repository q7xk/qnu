// kernel/arch/aarch64/scaffold/network.c: defines qnu_aarch64_network_init, qnu_aarch64_network_supported, qnu_aarch64_network_name.
#include <qnu/types.h>
/* QNU aarch64 network scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_network_init(void){ return 0; }
int qnu_aarch64_network_supported(void){ return 0; }
const char *qnu_aarch64_network_name(void){ return "aarch64 network scaffold"; }
