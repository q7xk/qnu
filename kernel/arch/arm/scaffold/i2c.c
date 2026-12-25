// kernel/arch/arm/scaffold/i2c.c: QNU i2c source module.
#include <qnu/types.h>
/* QNU arm i2c scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_i2c_init(void){ return 0; }
int qnu_arm_i2c_supported(void){ return 0; }
const char *qnu_arm_i2c_name(void){ return "arm i2c scaffold"; }
