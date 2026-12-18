#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; cd "$ROOT"
CC=${CC:-clang}; LD=${LD:-ld.lld}
mkdir -p build/user
CFLAGS="-target x86_64-unknown-none -ffreestanding -nostdlib -fno-pie -no-pie -fno-stack-protector -Iuser/lib"
"$CC" $CFLAGS -c user/lib/start.c -o build/user/start.o
for p in hello uname echo cat init ls sh testfork testsig testabi; do
  "$CC" $CFLAGS -c user/bin/$p.c -o build/user/$p.o
  "$LD" -nostdlib -static -no-pie -e _start build/user/start.o build/user/$p.o -o build/user/$p.elf
done
