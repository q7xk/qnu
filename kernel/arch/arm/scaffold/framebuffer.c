// kernel/arch/arm/scaffold/framebuffer.c: QNU framebuffer source module.
#include <qnu/types.h>
/* QNU arm framebuffer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm_framebuffer_init(void){ return 0; }
int qnu_arm_framebuffer_supported(void){ return 0; }
const char *qnu_arm_framebuffer_name(void){ return "arm framebuffer scaffold"; }
