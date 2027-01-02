# Builds userland ELF binaries: Zig start/libc + C user programs.
#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; cd "$ROOT"
CC=${CC:-clang}; LD=${LD:-ld.lld}; ZIG=${ZIG:-zig}
mkdir -p build/user
CFLAGS="-target x86_64-unknown-none -ffreestanding -nostdlib -fno-pie -no-pie -fno-stack-protector -Iuser/lib"
# Userland libc + start rewritten in Zig (clean-room, replaces libc.c/libc_ext.c/start.c)
"$ZIG" build-obj user/lib/start.zig -target x86_64-freestanding -O ReleaseSmall -femit-bin=build/user/start.o
"$ZIG" build-obj user/lib/libc.zig -target x86_64-freestanding -O ReleaseSmall -femit-bin=build/user/libc.o -Iuser/lib
for p in hello uname echo cat init ls sh testfork testsig testabi qnu_appdemo; do
  "$CC" $CFLAGS -c user/bin/$p.c -o build/user/$p.o
  "$LD" -nostdlib -static -no-pie -e _start build/user/start.o build/user/$p.o build/user/libc.o -o build/user/$p.elf
done
