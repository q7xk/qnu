// kernel/arch/arm64/scaffold/framebuffer.c: QNU framebuffer source module.
#include <qnu/types.h>
/* QNU arm64 framebuffer scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_framebuffer_init(void){ return 0; }
int qnu_arm64_framebuffer_supported(void){ return 0; }
const char *qnu_arm64_framebuffer_name(void){ return "arm64 framebuffer scaffold"; }
