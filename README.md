# QNU

**An independent operating-system kernel built from the ground up.**

QNU is an experimental, open-source kernel project exploring the foundations of a standalone operating system. Its primary implementation targets **x86_64** and combines freestanding C, Rust, and Zig components, with Limine used for booting.

QNU is not a Linux distribution, a Linux fork, or a modified version of another operating-system kernel. It is developed as an independent codebase.

> **Development status:** Experimental / pre-alpha. QNU is not ready for everyday use, production workloads, or installation on a primary machine. Features and hardware support are incomplete and may change.

## Project status

| Item | Current state |
| --- | --- |
| Version in source | `0.1-Alpha` |
| Development stage | Experimental / pre-alpha |
| Primary architecture | `x86_64` |
| Additional architecture work | `aarch64` and `riscv64` scaffolding |
| Boot protocol | Limine |
| Boot environments | UEFI and BIOS paths are present |
| Kernel design | Modular monolithic |
| Main implementation languages | C, Rust, Zig, and low-level assembly |
| Intended use | Research, experimentation, and kernel development |

The version above reflects the current source tree. It should not be interpreted as a stable release number.

## What exists today

The following is a high-level summary of code present in the repository. “Implemented” does not imply complete POSIX compatibility, broad hardware compatibility, or production-level reliability.

### Boot and CPU setup
- Limine-based x86_64 boot path.
- Early CPU setup, GDT, IDT, exception and interrupt handling.
- Serial logging and a basic kernel shell.
- ACPI table discovery and CPU feature detection.
- PCI device enumeration.

### Memory management
- Physical page allocation using a memory-map-backed bitmap.
- x86_64 virtual memory and page-table management.
- Kernel heap with free-list and slab allocation paths.
- User address-space support and user-memory range validation.
- NX page protection for non-executable user mappings.

### Processes and system calls
- Kernel threads and a preemptive round-robin scheduler foundation.
- Ring 3 user-mode execution.
- ELF64 loading for x86_64 user programs.
- Process and file-descriptor management.
- A growing Linux/POSIX-inspired system-call interface.
- Basic signals, pipes, process control, and user/kernel transitions.

System-call coverage is partial. Some interfaces are stubs or simplified implementations; QNU does not claim full Linux or POSIX ABI compatibility.

### Storage and filesystems
- A block-device abstraction and sector cache.
- MBR/GPT partition discovery.
- Storage-driver implementations for AHCI, NVMe, and VirtIO block devices.
- An in-memory VFS/RAMFS with subvolume, copy-on-write, and checksum concepts.
- FAT32 and CPIO initramfs components.
- Basic device and proc-style VFS nodes.

Persistent storage, filesystem compatibility, recovery behavior, and real-hardware support require further testing.

### Devices and input
- PIC/PIT and local APIC-related interrupt/timer code.
- IOAPIC initialization and interrupt routing work.
- TTY input, canonical/raw modes, echo, and basic job-control signals.
- USB core with xHCI/EHCI and HID-related work in progress.
- ACPI power-management routines.

USB and SMP support are incomplete. The presence of driver code does not mean every controller or device is supported.

### Userland
- A minimal in-tree userland and syscall-wrapper layer.
- A small set of static ELF utilities.
- A shell that can launch ELF programs from the virtual filesystem.

This is an early bring-up environment, not a general-purpose user space.

## Architecture support

| Architecture | Status |
| --- | --- |
| x86_64 | Primary development target |
| AArch64 | Early scaffold; not a usable port |
| RISC-V 64 | Early scaffold; not a usable port |

The Makefile contains additional architecture selectors, but their presence should not be taken as evidence of working ports. x86_64 is the only primary target at this stage.

## Languages and code organization

QNU uses multiple languages for low-level experimentation:

- **C:** kernel core, memory management, scheduling, drivers, and system-call handling.
- **Rust (`no_std`):** selected kernel services, storage abstractions, and filesystem components.
- **Zig:** freestanding entry and architecture-level components.
- **Assembly:** low-level CPU and interrupt support where required.

The main source areas are:

| Path | Purpose |
| --- | --- |
| `kernel/core/` | Kernel initialization, processes, syscalls, TTY, and core services |
| `kernel/arch/` | Architecture-specific code |
| `kernel/mm/` | Physical/virtual memory and heap |
| `kernel/sched/` | Scheduling |
| `kernel/drivers/` | Device drivers |
| `kernel/rust/` | Rust kernel components |
| `kernel/zig/` | Zig components |
| `boot/` | Limine configuration and boot assets |
| `linker/` | Linker scripts |
| `user/` | Minimal userland components |
| `scripts/` | Development and test scripts |
| `docs/` | Project documentation |

For more detail, see [ARCHITECTURE.md](ARCHITECTURE.md), [BUILDING.md](BUILDING.md), and [ROADMAP.md](ROADMAP.md).

## Build

The default Makefile target builds the x86_64 kernel ELF. It does not, by itself, create a bootable ISO or disk image.

### Requirements

The build expects a freestanding toolchain and boot-image utilities, including:

- Clang
- LLVM `ld.lld`
- Rust compiler (`rustc`) with the `x86_64-unknown-none` target
- Zig (the project has been developed with Zig 0.15.x)
- Limine boot files
- mtools
- xorriso for ISO creation

QEMU and OVMF/EDK2 firmware are needed for the automated virtual-machine boot test. Tool availability and paths depend on the host distribution.

### Build the kernel

```sh
make ARCH=x86_64
```

Expected kernel output:

```text
build/x86_64/qnu.elf
```

### Create a disk image

```sh
make ARCH=x86_64 build/x86_64/qnu.img
```

### Create an ISO image

```sh
make ARCH=x86_64 build/x86_64/qnu.iso
```

### Run the boot smoke test

```sh
./scripts/test_boot.sh
```

The script attempts UEFI and BIOS boots in QEMU and checks serial output for expected initialization messages. It currently contains environment-specific default paths for QEMU, OVMF, and supporting libraries; configure those paths for your machine before relying on it.

### Clean build artifacts

```sh
make clean
```

## Testing and reliability

QNU is under active development. The repository includes a QEMU boot smoke test, but a successful boot test is not equivalent to comprehensive kernel validation.

Testing still needs to expand across:
- Memory allocation, mapping, and protection edge cases.
- Interrupt delivery and timer behavior across different virtual machines and hardware.
- Scheduler, process, syscall, and signal correctness.
- Storage-driver behavior and filesystem integrity.
- USB controller and device compatibility.
- SMP startup, synchronization, and inter-processor communication.
- Failure handling and recovery.

Do not use important data or production hardware for testing. Prefer disposable QEMU images and virtual machines.

## Known limitations

- x86_64 is the only primary target; AArch64 and RISC-V are scaffolds.
- SMP bring-up is incomplete; detecting multiple CPUs does not mean they are online or scheduling work.
- The PIT remains the scheduler tick source; APIC timer work is not a complete replacement.
- USB support is partial.
- Networking, graphics, and audio stacks are not implemented as complete subsystems.
- The syscall layer is partial and is not Linux ABI or full POSIX compatibility.
- There is no general-purpose desktop environment or production-ready userland.
- Hardware compatibility and filesystem robustness have not been established.

## Roadmap

Development priorities include:
1. Make x86_64 boot, memory management, interrupts, and scheduling more robust.
2. Improve process isolation and system-call correctness.
3. Expand automated tests and reproducible QEMU workflows.
4. Stabilize storage, VFS, and filesystem behavior.
5. Complete SMP initialization and synchronization.
6. Improve USB support and begin networking work.
7. Mature additional architecture ports after the primary target is more stable.

See [ROADMAP.md](ROADMAP.md) for the tracked development plan.

## Contributing

Contributions, bug reports, testing, and technical review are welcome.

Before submitting a change:
1. Read [CONTRIBUTING.md](CONTRIBUTING.md).
2. Keep architecture-specific code under the appropriate `kernel/arch/<arch>/` directory.
3. Prefer small, focused changes.
4. Document low-level interfaces and FFI boundaries.
5. Test changes in QEMU where possible and include the steps and logs needed to reproduce results.

Please do not describe unfinished features as stable or fully supported.

## License

See [LICENSE](LICENSE) for the license text.

**Repository metadata currently needs reconciliation:** `LICENSE` contains the Mozilla Public License 2.0, while `Cargo.toml` declares `GPL-2.0-only`. These declarations conflict. Confirm the intended project-wide licensing and update the package metadata before making a release.

---

QNU is an independent kernel project. Its goal is to grow through careful implementation, testing, and community contribution—not through claims of completeness.
