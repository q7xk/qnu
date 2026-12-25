// kernel/arch/aarch64/scaffold/elf.c: defines qnu_aarch64_elf_init, qnu_aarch64_elf_supported, qnu_aarch64_elf_name.
#include <qnu/types.h>
/* QNU aarch64 elf scaffold.
 * Real port work must replace this with hardware/arch-specific implementation.
 */
int qnu_aarch64_elf_init(void){ return 0; }
int qnu_aarch64_elf_supported(void){ return 0; }
const char *qnu_aarch64_elf_name(void){ return "aarch64 elf scaffold"; }
