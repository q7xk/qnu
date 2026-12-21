#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; cd "$ROOT"
CC=${CC:-clang}; LD=${LD:-ld.lld}
mkdir -p build/user
CFLAGS="-target x86_64-unknown-none -ffreestanding -nostdlib -fno-pie -no-pie -fno-stack-protector -Iuser/lib"
"$CC" $CFLAGS -c user/lib/start.c -o build/user/start.o
"$CC" $CFLAGS -c user/lib/string.c -o build/user/string.o
for p in hello uname echo cat init ls sh testfork testsig testabi testexec testperm; do
  "$CC" $CFLAGS -c user/bin/$p.c -o build/user/$p.o
  "$LD" -nostdlib -static -no-pie -e _start build/user/start.o build/user/string.o build/user/$p.o -o build/user/$p.elf
done
# Rust multicall coreutils (user/rust-utils): one staticlib, linked with
# the same C _start, stripped before embedding.
RUSTC=${RUSTC:-rustc}
"$RUSTC" --target x86_64-unknown-none -C opt-level=2 -C debuginfo=0 -C strip=symbols -C panic=abort --crate-type staticlib user/rust-utils/src/lib.rs -o build/user/utils_rust.a
"$LD" -nostdlib -static -no-pie -e _start build/user/start.o build/user/utils_rust.a -o build/user/utils.elf
strip build/user/utils.elf
# Regenerate the embedded blobs in kernel/core/userland_bins.c
python3 scripts/gen_userland_bins.py
