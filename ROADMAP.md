# QNU Roadmap

## 0.1 (released)

### Boot and core
- [x] Limine UEFI/BIOS boot, x86_64 entry, GDT/TSS, IDT, exception and IRQ stubs
- [x] Serial/framebuffer console and kernel shell
- [x] ACPI table discovery, CPUID detection, PCI enumeration
- [x] LAPIC and IOAPIC init, PIT tick source, keyboard routing

### Memory and safety
- [x] PMM bitmap allocator with spinlocks
- [x] VMM with per-process address spaces, NX and page-table-based user-range validation
- [x] Free-list heap with spinlocks (slab path removed)
- [x] SMEP when supported; SMAP intentionally disabled

### Processes and ABI
- [x] Kernel threads and preemptive Ring 3 scheduling
- [x] `fork`, `execve` (argv/envp), blocking `wait4`, exit-status propagation
- [x] Per-process FD tables and CWD
- [x] Signals: `kill`, `rt_sigaction`, `rt_sigprocmask`, `rt_sigreturn`, user trampoline
- [x] Extended syscall ABI: stat family, lseek, mmap/mprotect/munmap, clock, sleep, poll/select, futex, umask, gettid/set_tid_address, arch_prctl, socketpair, getrandom, prctl

### Storage and filesystems (Rust)
- [x] Block layer + cache, MBR/GPT partition scanning
- [x] AHCI, NVMe, VirtIO-blk, RAM disk drivers
- [x] RAMFS VFS with subvolumes, CoW, lazy CRC32 checksums, snapshots
- [x] FAT32 read/write/list and full `fsck`
- [x] CPIO `newc` initramfs loader

### Devices and userland
- [x] TTY canonical/raw modes, echo, job-control signals
- [x] USB core/xHCI/EHCI/HID groundwork
- [x] Early in-kernel networking stack (VirtIO-net, Ethernet/ARP/IPv4/UDP/TCP)
- [x] Minimal static ELF utilities and syscall wrappers
- [x] Userland tests: ABI, fork/wait, signal handler

## 0.2 (in progress)

- [ ] Complete SMP AP bring-up and per-CPU scheduling
- [ ] Make the LAPIC timer the primary scheduler tick source
- [ ] Wire the in-kernel network stack to socket syscalls
- [ ] Improve USB device support and storage robustness on real hardware
- [ ] Expand automated tests beyond the QEMU boot smoke test
- [ ] Make AArch64 and RISC-V 64 bootable beyond scaffold stage

## Later

- [ ] Persistent root filesystem and broader filesystem support
- [ ] Full POSIX signal semantics and threading
- [ ] Richer userland, graphics and audio
- [ ] Hardware validation outside emulated environments

See [README.md](README.md) for the current feature summary and known limitations.
