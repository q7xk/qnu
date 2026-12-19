# Testing QNU 0.1

## Build verification

```sh
make clean
make ARCH=x86_64
```

A successful build produces `build/x86_64/qnu.elf`. See [BUILDING.md](../BUILDING.md) for toolchain requirements.

## Boot smoke test

```sh
./scripts/test_boot.sh
```

The script builds the kernel, creates a UEFI FAT image, boots QEMU with OVMF and checks serial output for the expected initialization messages:

- `QNU Kernel 0.1`
- `[C] Core initialized`
- `[RUST] Safe kernel components initialized`
- `[ZIG] System components initialized`
- `[OK] Memory manager initialized`
- `[OK] Interrupt manager initialized`
- `[OK] Timer initialized`
- `QNU: Kernel initialized successfully.`

It also performs a BIOS/ISO boot check. QEMU, OVMF and library paths in the script are environment-specific; adjust them for your host.

## Userland tests

The kernel can auto-run a test program at shell startup via a compile-time define:

```sh
make clean
make ARCH=x86_64 CC='clang -DQNU_TEST_AUTOEXEC'   # hello
make ARCH=x86_64 CC='clang -DQNU_TEST_FORK'       # fork/wait4
make ARCH=x86_64 CC='clang -DQNU_TEST_SIG'        # signal handler + sigreturn
make ARCH=x86_64 CC='clang -DQNU_TEST_ABI'        # syscall ABI sweep
```

Expected highlights:

| Hook | Expected serial output |
| --- | --- |
| `QNU_TEST_AUTOEXEC` | `Hello from QNU ring3!`, then `pid=1 exit=0` |
| `QNU_TEST_FORK` | `fork pid=...`, child `exiting 7`, parent `wait4=... status=1792` (7 << 8) |
| `QNU_TEST_SIG` | `handler ran`, then `after kill`, clean exit |
| `QNU_TEST_ABI` | valid values for clock/fstat/lseek/mmap/mprotect/munmap/arch_prctl/umask/gettid/socketpair/poll/futex/nanosleep/getrandom/getcwd/brk, then clean exit |

Combine defines to run several programs in one boot.

## Manual shell checks

- `help`, `uname -a`, `version` — shell and version banner
- `mem`, `memmap`, `heap`, `free` — memory manager state
- `pci`, `acpi`, `cpu`, `ticks` — device and interrupt state
- `ps` — scheduler tasks
- `ls /`, `cat /hello.txt`, `info /bin/hello` — VFS
- `mount`, `fsck vda` — partition scan and FAT32 consistency check
- `exec /bin/hello` — Ring 3 process launch

## Debugging

- Serial output goes to COM1; use `-serial stdio` with QEMU.
- Page faults log vector, error code, RIP/RSP, CR2 and then panic.
- `sched_ps()` output shows task states and the current task (`*`).
- When changing assembly frames (`kernel/arch/x86_64/.../syscall.zig`, `isr_stubs.zig`, `context.zig`), keep the C `task_frame_t` layout in `kernel/include/qnu/frame.h` in sync (176 bytes).

## Known test limitations

- Only x86_64 is validated; other Makefile architecture selectors are scaffolds.
- SMP, USB devices and real hardware paths are not covered by automated tests.
- The boot script assumes specific QEMU/OVMF paths and is not portable by default.
