# Building QNU 0.1

QNU is built with a freestanding LLVM/Rust/Zig toolchain. The instructions below assume a Linux host. All outputs go to `build/<arch>/`.

## Requirements

| Tool | Purpose | Notes |
| --- | --- | --- |
| `clang` | C11 freestanding compilation | Built with `-ffreestanding -fno-pic -mcmodel=kernel` |
| `ld.lld` | Linking | Linker scripts are in `linker/` |
| `rustc` | Rust `staticlib` | Requires the `x86_64-unknown-none` target; `panic=abort` |
| `zig` 0.15.x | Low-level objects | Boot entry, GDT flush, context switch, syscall and ISR/IRQ stubs |
| `mtools` | FAT image creation | `mformat`, `mmd`, `mcopy` |
| `xorriso` | ISO creation | Used by the `*.iso` target |
| Limine | Bootloader files | `BOOTX64.EFI`, BIOS files under `/usr/share/limine` by default |
| `qemu-system-x86_64`, OVMF | Boot testing | Only needed for `scripts/test_boot.sh` or `make run` |

NASM is no longer required: assembly is expressed as Zig naked functions.

## Build the kernel

```sh
make ARCH=x86_64
```

Output: `build/x86_64/qnu.elf`

Useful overrides:

```sh
make ARCH=x86_64 \
  CC=clang \
  RUSTC=/path/to/rustc \
  ZIG=/path/to/zig \
  NASM=/path/to/nasm
```

`NASM` is retained for compatibility but unused by the x86_64 build.

## Build bootable images

```sh
make ARCH=x86_64 build/x86_64/qnu.img   # UEFI FAT disk image (64 MiB)
make ARCH=x86_64 build/x86_64/qnu.iso   # BIOS + UEFI ISO
```

The image target expects Limine files in `/usr/share/limine`; adjust the Makefile or install the files there for your distribution.

## Userland

The in-tree static ELF utilities are built separately:

```sh
bash scripts/build_userland.sh
```

The script produces `build/user/<name>.elf` and uses `user/lib/start.c` plus `user/lib/syscall.h`. Their bytes are embedded in `kernel/core/userland_bins.c` and installed into VFS `/bin` by `userland_install()`.

## Testing hooks

The kernel supports compile-time auto-run hooks used by the QEMU tests:

```sh
make ARCH=x86_64 CC='clang -DQNU_TEST_AUTOEXEC'   # exec /bin/hello at shell init
make ARCH=x86_64 CC='clang -DQNU_TEST_FORK'       # exec /bin/testfork
make ARCH=x86_64 CC='clang -DQNU_TEST_SIG'        # exec /bin/testsig
make ARCH=x86_64 CC='clang -DQNU_TEST_ABI'        # exec /bin/testabi
```

See [docs/TESTING.md](docs/TESTING.md) for what each test verifies.

## Run in QEMU

The `run` target and `scripts/test_boot.sh` contain environment-specific default paths for QEMU, OVMF and shared libraries. Provide these for your host, or edit the script, then run:

```sh
./scripts/test_boot.sh
```

Serial output is written to COM1; capture with `-serial stdio`.

## Clean

```sh
make clean
```

## Other architectures

`make ARCH=aarch64`, `riscv64` and the other selectors in the Makefile compile scaffolds only. They do not produce usable kernels; x86_64 is the supported target for 0.1.
