// kernel/arch/aarch64/scaffold/i2c.c: defines qnu_aarch64_i2c_init, qnu_aarch64_i2c_supported, qnu_aarch64_i2c_name.
#include <qnu/types.h>
/* QNU aarch64 i2c scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_i2c_init(void){ return 0; }
int qnu_aarch64_i2c_supported(void){ return 0; }
const char *qnu_aarch64_i2c_name(void){ return "aarch64 i2c scaffold"; }
