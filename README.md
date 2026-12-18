# QNU Kernel 0.0.9

**An independent kernel, built from the ground up.**

QNU is an independent, open-source operating system kernel written from scratch in C, Assembly, Rust, and Zig. It is a modular monolithic kernel targeting `x86_64` with UEFI boot via Limine.

QNU is not a fork, derivative, or modification of Linux, FreeBSD, OpenBSD, NetBSD, XNU, GNU Hurd, MINIX, or any other existing operating system kernel.

## Status

- Version: `0.0.9`
- Stage: Experimental / Pre-alpha
- Architecture: `x86_64` (primary), `aarch64`/`riscv64` (scaffold)
- Boot: `UEFI/BIOS` (Limine)
- Kernel: Modular monolithic
- License: `GPL-2.0-only`

## Multi-arch (scaffold)

```bash
make ARCH=x86_64          # full kernel
make ARCH=aarch64         # aarch64 scaffold (compiles, minimal)
make ARCH=riscv64         # riscv64 scaffold (compiles, minimal)
```

## 0.0.9 Features

- Per-process address space isolation: separate PML4, kernel-half sharing, CR3 switch on exec
- Ring 3 usermode (`iretq`), TSS.RSP0, per-process kernel syscall stack
- ELF64 loader (PT_LOAD segments, user mappings)
- Syscall ABI expanded: `read/write/open/close/fstat/ioctl/pipe/dup/dup2/brk/getpid/exit/wait4(stub)/kill/uname/getcwd/chdir/getppid/arch_prctl/getdents64/clock_gettime(stub)/exit_group`
- `/dev/null`, `/dev/zero`, `/dev/console`, `/proc` VFS nodes; basic pipe/dup fd types
- Process basics: process table, pid/ppid, fd table, exec/exit/kill/ps scaffolding
- Minimal in-tree userland libc/syscall wrappers; static ELF64 binaries in `/bin` (`hello`, `uname`, `echo`, `cat`)
- Shell `exec` command runs real ELF binaries from VFS
- GNU/FreeBSD-like shell builtins retained
- **Rust conversions**: `string/mem`, `HAL`, `PIT`, `panic/assert`, `CRC32` services implemented in Rust (`kernel/rust/src/lib.rs`)
- **Zig**: init component in Zig source; Makefile has zig fallback stub when zig toolchain is unavailable
- **Process/multitasking**: preemptive round-robin scheduling of kernel threads and Ring 3 processes (PIT tick source), `fork`, blocking `wait4`, per-process fd tables/CWD, address-space clone on fork, exit-status propagation
- **Signals**: `kill`/`rt_sigaction`/`rt_sigprocmask`/`rt_sigreturn`, default actions plus custom user handlers via a user-mode trampoline
- **Syscall ABI**: `stat`/`fstat`/`newfstatat`, `lseek`, `mmap`/`mprotect`/`munmap`, `clock_gettime`, `nanosleep`, `poll`/`select`, `futex`, `umask`, `gettid`/`set_tid_address`, `arch_prctl` (FS/GS bases), `socketpair(AF_UNIX)`, `getrandom`, `prctl`
- **Memory protection**: NX on non-executable user pages, `user_range_ok` validates present/user/write/exec permissions against live page tables, SMEP enabled when supported
- **Rust storage/FS stack**: block layer + cache, MBR/GPT partition scan, FAT32 read/write/list + full fsck, initramfs CPIO parser, ramfs VFS (subvol/CoW/checksum), mount manager, AHCI/NVMe/virtio-blk drivers and disk discovery all in `kernel/rust/src/`
- **TTY**: canonical/raw input, echo, signal generation and job control (`kernel/core/tty.c`)
- **Limitations**: SMAP intentionally disabled (no `stac`/`clac` on all CPUs); no full POSIX realtime signals; no ext4/minix on-disk FS; no GNU/FreeBSD ports; SMP AP bring-up is still a scaffold

## Project Structure

See [ARCHITECTURE.md](ARCHITECTURE.md) for details.

## Build & Run

See [BUILDING.md](BUILDING.md).

## Roadmap

See [ROADMAP.md](ROADMAP.md).

## License

GPL-2.0-only. See [LICENSE](LICENSE).
