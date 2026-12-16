#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; cd "$ROOT"
CC=${CC:-clang}; LD=${LD:-ld.lld}; NASM=${NASM:-nasm}
mkdir -p build/user
"$NASM" -f elf64 user/lib/start.asm -o build/user/start.o
for p in hello uname echo cat init ls sh testfork testsig; do
  "$CC" -target x86_64-unknown-none -ffreestanding -nostdlib -fno-pie -no-pie -fno-stack-protector -Iuser/lib -c user/bin/$p.c -o build/user/$p.o
  "$LD" -nostdlib -static -no-pie -e _start build/user/start.o build/user/$p.o -o build/user/$p.elf
done
