// kernel/arch/arm64/scaffold/elf.c: QNU elf source module.
#include <qnu/types.h>
/* QNU arm64 elf scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_arm64_elf_init(void){ return 0; }
int qnu_arm64_elf_supported(void){ return 0; }
const char *qnu_arm64_elf_name(void){ return "arm64 elf scaffold"; }
