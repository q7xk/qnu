# QNU 0.2-christmas

**Independent kernel. Built from the ground up.**

QNU is an experimental, open-source operating-system kernel written from scratch in C11, Rust (`no_std`), Zig and a small amount of assembly. It targets **x86_64** and boots through Limine in UEFI and BIOS environments. QNU is not a Linux distribution or a derivative of any existing kernel.

> **Status:** 0.1 is a development milestone, not a production release. The kernel is suitable for research, experimentation and QEMU testing. Hardware support and POSIX compatibility are deliberately incomplete.

## At a glance

| | |
| --- | --- |
| Release | `0.1` |
| Stage | Experimental / pre-alpha |
| Primary architecture | `x86_64` |
| Other architectures | `aarch64`, `riscv64` and others are scaffolds only |
| Design | Modular monolithic kernel |
| Boot | Limine (UEFI and BIOS/ISO) |
| Languages | C11, Rust `no_std`, Zig freestanding, assembly |
| License | MPL-2.0 (see [LICENSE](LICENSE)) |

## What QNU 0.1 includes

### Boot and CPU
- Limine-based boot with UEFI FAT image and BIOS ISO targets.
- GDT/TSS, IDT, exception and IRQ handling implemented as Zig naked-asm stubs.
- ACPI table discovery (RSDP/XSDT/MADT), CPUID feature detection, PCI enumeration.
- Serial logging and an interactive kernel shell.

### Memory
- Bitmap-backed physical page allocator with spinlock protection.
- 4-level x86_64 paging with per-process address spaces, kernel-half sharing, copy-on-fork cloning.
- NX protection for non-executable user pages, SMEP where supported, page-table-aware user-range validation.
- Free-list kernel heap with grow/coalesce and spinlock protection.

### Processes and scheduling
- Preemptive round-robin scheduling of kernel threads and Ring 3 processes (PIT tick source).
- `fork`, `execve` (argv + envp), `wait4`, `exit`, per-process file-descriptor tables and CWD.
- Basic signals: `kill`, `rt_sigaction`, `rt_sigprocmask`, `rt_sigreturn` with user-mode trampoline.
- ELF64 user programs, TSS.RSP0 kernel stacks, MSR-based syscall entry.

### System calls
A Linux-inspired x86_64 syscall ABI including `read/write/open/close`, `stat/fstat/newfstatat`, `lseek`, `brk`, `mmap/mprotect/munmap`, `pipe/dup/dup2`, `poll/select`, `nanosleep`, `futex`, `clock_gettime`, `getpid/gettid/set_tid_address`, `umask`, `arch_prctl`, `getdents64`, `uname`, `getrandom`, `prctl`, `socketpair(AF_UNIX)` and process/signal calls. It is **not** a complete Linux or POSIX implementation; unsupported calls return `-ENOSYS` and several interfaces are simplified.

### Storage and filesystems (implemented in Rust)
- Block-device layer and sector cache.
- MBR and GPT partition discovery.
- AHCI, NVMe, VirtIO-blk and RAM disk drivers.
- RAMFS VFS with subvolumes, copy-on-write and CRC32 checksums.
- FAT32 read/write/list and full `fsck`, CPIO `newc` initramfs loader, mount manager.

### Devices and userland
- PIC/PIT, LAPIC and IOAPIC interrupt/timer work.
- TTY subsystem with canonical/raw modes, echo, Ctrl-C/Z/\\ signals and job-control primitives.
- Partial USB stack (core, xHCI/EHCI, HID).
- Early in-kernel networking code (VirtIO-net, Ethernet/ARP/IPv4/UDP/TCP); POSIX socket syscalls are not wired to it yet.
- Minimal static ELF utilities (`hello`, `uname`, `echo`, `cat`, `ls`, `sh`, `init`) and syscall wrappers in `user/lib`.

## Repository layout

| Path | Contents |
| --- | --- |
| `kernel/core/` | Boot glue, `kmain`, processes, syscalls, ELF loader, VFS-facing glue, shell, TTY, signals, selftests |
| `kernel/arch/` | Architecture-specific code and Zig low-level stubs (`x86_64` is primary) |
| `kernel/mm/` | PMM, VMM and heap |
| `kernel/sched/` | Scheduler and task switching |
| `kernel/drivers/` | C-side device interfaces |
| `kernel/rust/src/` | Rust services: storage, filesystems, block layer, CRC32, HAL primitives |
| `kernel/zig/src/` | Minimal Zig init component |
| `boot/` | Limine configuration |
| `linker/` | Linker scripts |
| `user/` | Userland sources and syscall wrappers |
| `scripts/` | Build and boot-test helpers |
| `docs/` | Additional documentation |

See [ARCHITECTURE.md](ARCHITECTURE.md) for the internal design.

## Build and run

```sh
make ARCH=x86_64                         # build/x86_64/qnu.elf
make ARCH=x86_64 build/x86_64/qnu.img    # UEFI FAT image
make ARCH=x86_64 build/x86_64/qnu.iso    # BIOS/UEFI ISO
./scripts/test_boot.sh                   # QEMU smoke test (environment-dependent paths)
```

Full requirements and tool overrides are in [BUILDING.md](BUILDING.md). Testing details are in [docs/TESTING.md](docs/TESTING.md).

## Known limitations

- Only x86_64 is a real target; other architectures are scaffolds.
- SMP AP bring-up is incomplete; multiple CPUs are not scheduled yet.
- The PIT remains the scheduler tick source; the LAPIC timer is calibrated but not the primary tick.
- USB, networking, graphics and audio are incomplete or not exposed as usable subsystems.
- No full POSIX userland, no persistent root filesystem mounted by default, no production hardware validation.
- SMAP is intentionally disabled for CPU/emulator compatibility; SMEP is enabled when supported.

## Roadmap and contributing

See [ROADMAP.md](ROADMAP.md) for the development plan and [CONTRIBUTING.md](CONTRIBUTING.md) for the contribution workflow. Direct pushes to `main` are blocked by repository rules: submit a pull request.

QNU is released under the Mozilla Public License 2.0. See [LICENSE](LICENSE).
