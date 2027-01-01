# QNU 0.1 Architecture

QNU is a modular monolithic kernel for `x86_64`. Core subsystems are written in freestanding C11; low-level stubs are Zig naked functions with inline assembly; storage and filesystem logic lives in a `no_std` Rust static library. Architecture-specific code is isolated under `kernel/arch/<arch>/`.

## Language boundaries

| Language | Responsibility | Key locations |
| --- | --- | --- |
| C11 | Kernel init, PMM/VMM/heap, scheduler, processes, syscalls, ELF, shell, TTY, signals, ACPI/PCI, C-side drivers | `kernel/core/`, `kernel/mm/`, `kernel/sched/`, `kernel/drivers/` |
| Rust `no_std` | Block layer + cache, MBR/GPT, FAT32, initramfs, RAMFS VFS, mount manager, AHCI/NVMe/virtio-blk/ramdisk, CRC32, HAL helpers, kernel reference tables | `kernel/rust/src/` |
| Zig freestanding | Boot entry, GDT/TSS flush, context switch, ISR/IRQ stubs, syscall entry, userland start | `kernel/arch/x86_64/`, `kernel/zig/src/`, `user/lib/start.zig` |

Rust exports `#[no_mangle] extern "C"` functions declared in the C headers; C calls them directly after linking the Rust `staticlib`. Zig objects are linked directly and export naked functions with the C ABI.

## Boot flow

1. Limine loads `boot/qnu.elf` from the UEFI FAT image or BIOS ISO and provides the memory map, HHDM offset and framebuffer.
2. `_start` (Zig) sets up the stack and calls `kmain`.
3. `boot_init` validates the Limine base revision and caches boot information.
4. Serial/console logging, GDT/TSS and IDT are initialized.
5. Rust and Zig components are initialized.
6. PMM, VMM and heap are brought up.
7. CPUID, ACPI, LAPIC, IOAPIC, PCI, SMP scaffolding, module registry and block devices are initialized.
8. The Rust storage stack registers RAM disk, AHCI, NVMe and virtio-blk devices.
9. VFS, userland binaries, processes and syscalls are initialized.
10. Interrupts and the PIT are enabled; a kernel idle thread is created; `sched_start()` enters the scheduler.

## Memory management

- **PMM**: bitmap over Limine usable regions. `pmm_alloc_page`, `pmm_alloc_pages` and `pmm_free_page` are spinlock-protected and return HHDM-mapped pages.
- **VMM**: 4-level paging. Each process gets its own PML4 with the kernel half shared. `vmm_map_to` sets `PTE_USER` on intermediate tables only for user mappings; kernel mappings stay supervisor-only. `vmm_range_ok` walks live page tables for syscall user-buffer validation.
- **Protection**: NX bit on non-executable user pages, SMEP enabled when CPUID reports support, ELF segments mapped writable for loading then protected according to `PF_W`/`PF_X`.
- **Heap**: coalescing free-list in the kernel half, spinlock-protected, grows through PMM+VMM. The old slab path was removed in 0.1.

## Interrupts

- 32 CPU exception vectors and 16 ISA IRQ vectors plus vector 48 for the LAPIC timer, all routed through Zig stubs that save a uniform 176-byte register frame.
- Common stubs call the C handler, then `sched_switch_from_interrupt` and return through `iretq` on the selected task's kernel stack.
- PIT IRQ0 and keyboard IRQ1 are routed via IOAPIC/PIC; IRQ0 drives `sched_tick()`. LAPIC timer is calibrated but the PIT remains the scheduler tick source.
- Exceptions log vector, error code, RIP/RSP and CR2 for page faults, then panic.

## Scheduling and processes

- `task_t` entries represent kernel threads and user processes. Each owns a kernel stack and a saved register frame; switching updates CR3, TSS.RSP0 and FS/GS bases.
- Round-robin selection on timer ticks and blocking syscalls; sleeping tasks wake on tick or futex/kill events.
- `proc_t` holds pid/ppid, uid/gid, fd table, CWD, address space, brk, maskable signals and exit status. `fork` deep-clones address spaces and FD tables; `wait4` blocks and reaps zombies with `exit_code << 8`.
- Signals use default actions or user handlers delivered through a mapped trampoline that calls `rt_sigreturn`.

## System calls

`syscall_entry` (Zig) builds the interrupt-style frame, saves it in the current task and dispatches through `syscall_dispatch` (C). Return paths can reschedule or deliver signals before `iretq`. User buffers are validated against page tables; copy helpers and paths use explicit user-range checks. The ABI is Linux-inspired but partial; see [README.md](README.md) for the implemented set.

## Storage and filesystems (Rust)

- `blk.rs`: device registry and synchronous read/write API; `blk_cache.rs`: 32-entry sector cache.
- `part.rs`: MBR primary-partition and GPT entry scanning; the shell `mount`/`fsck` commands use it to find the FAT32 start LBA.
- `fat32.rs`: boot-sector parsing, FAT chain walking, directory listing, file read/write and full consistency checks in `fat32_fsck`.
- `initramfs.rs`: CPIO `newc` parser that populates the VFS.
- `vfs.rs`: RAMFS tree with subvolumes, copy-on-write files, CRC32 checksums (computed lazily), recursive node cleanup and Fat32 mount materialization.
- `ahci.rs`, `nvme.rs`, `virtio_blk.rs`, `ramdisk.rs`, `disk.rs`: hardware drivers and discovery, all in Rust.

## Devices, TTY and signals

- TTY (`kernel/core/tty.c`) provides canonical/raw input, echo, line editing and Ctrl-C/Z/\\ signal generation with foreground process-group tracking.
- `signal.c` implements process-group signal delivery used by the TTY and syscall layer.
- USB core/xHCI/EHCI/HID code exists but is partial; networking code exists in-kernel but is not yet exposed through socket syscalls.

## SMP and other architectures

Spinlocks, LAPIC IPI and TLB shootdown scaffolding exist, but AP bring-up is not complete: only one CPU is scheduled. `aarch64`, `riscv64`, `arm`, `x86`, `power`, `powerpc`, `sparc` and `mips` directories contain boot/linker scaffolds and placeholder files; they are not usable ports.

## Userland

`user/` contains minimal static ELF64 programs and syscall wrappers. `scripts/build_userland.sh` builds them with Clang/ld.lld and `user/lib/start.c`; `userland_install()` embeds the resulting ELFs into the VFS at `/bin`. The shell `exec` command launches them as Ring 3 processes. `user/bin/testabi.c`, `testfork.c` and `testsig.c` exercise the syscall ABI, process management and signals.
