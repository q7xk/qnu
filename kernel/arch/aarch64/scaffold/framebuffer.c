// kernel/arch/aarch64/scaffold/framebuffer.c: defines qnu_aarch64_framebuffer_init, qnu_aarch64_framebuffer_supported, qnu_aarch64_framebuffer_name.
#include <qnu/types.h>
/* QNU aarch64 framebuffer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_framebuffer_init(void){ return 0; }
int qnu_aarch64_framebuffer_supported(void){ return 0; }
const char *qnu_aarch64_framebuffer_name(void){ return "aarch64 framebuffer scaffold"; }
