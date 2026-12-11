#include <qnu/types.h>
/* QNU riscv framebuffer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_riscv_framebuffer_init(void){ return 0; }
int qnu_riscv_framebuffer_supported(void){ return 0; }
const char *qnu_riscv_framebuffer_name(void){ return "riscv framebuffer scaffold"; }
