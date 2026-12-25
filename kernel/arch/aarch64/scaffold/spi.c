// kernel/arch/aarch64/scaffold/spi.c: defines qnu_aarch64_spi_init, qnu_aarch64_spi_supported, qnu_aarch64_spi_name.
#include <qnu/types.h>
/* QNU aarch64 spi scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_spi_init(void){ return 0; }
int qnu_aarch64_spi_supported(void){ return 0; }
const char *qnu_aarch64_spi_name(void){ return "aarch64 spi scaffold"; }
