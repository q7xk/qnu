# QNU Kernel Architecture

QNU is a multi-language operating system kernel combining **C11**, **Rust (`no_std`)**, and **Zig** (freestanding) for x86_64 (primary target) with early boot scaffolds for additional architectures.

## Language Responsibilities

- **Zig (`kernel/arch/*/boot/*.zig`, `kernel/arch/x86_64/*/*.zig`, `user/lib/start.zig`):**
  - Low-level CPU boot entry, stack setup, GDT/TSS flush, context switching, ISR/IRQ stubs, and `syscall` entry.
- **Rust (`kernel/rust/src/`):**
  - Memory/string primitives (`memset`, `memcpy`, `memmove`, `memcmp`, `strlen`), CRC32, HAL primitives.
  - Block device abstraction (`blk.rs`), sector cache (`blk_cache.rs`), MBR/GPT partition scanner (`part.rs`), mount table (`mount.rs`).
  - Storage drivers: `ahci.rs`, `nvme.rs`, `virtio_blk.rs`, `ramdisk.rs`, `disk.rs`.
  - Filesystems: CoW/checksummed RAMFS VFS (`vfs.rs`), FAT32 (`fat32.rs`), CPIO newc initramfs (`initramfs.rs`).
- **C11 (`kernel/core/`, `kernel/mm/`, `kernel/sched/`, `kernel/drivers/`):**
  - Core kernel initialization (`kmain.c`), PMM/VMM/Heap (`kernel/mm/`), scheduler & processes (`sched.c`, `proc.c`), ELF loader (`elf.c`), syscalls (`syscall.c`), ACPI & Power Management (`acpi.c`, `acpi_pm.c`), SMP (`smp.c`), TTY (`tty.c`), POSIX signals (`signal.c`), USB/xHCI/EHCI/HID (`usb.c`, `xhci.c`, `ehci.c`, `usb_hid.c`), and kernel self-tests (`selftest.c`).

## Subsystem Status

| Subsystem | Status | Notes |
| --- | --- | --- |
| x86_64 Boot, GDT, IDT, Syscall | **Implemented** | Zig naked/inline-asm stubs |
| PMM, VMM, Heap | **Implemented** | Spinlock primitives added in `spinlock.h` |
| SMP / Multi-core | **Partially Implemented** | LAPIC INIT-SIPI-SIPI, IPI, TLB shootdown, honest AP ack |
| Storage (AHCI, NVMe, VirtIO-blk, RAMDisk) | **Implemented (Rust)** | Sector I/O + block cache + MBR/GPT |
| VFS (RAMFS) & FAT32 | **Implemented (Rust)** | RAMFS with CoW/CRC32; FAT32 read/write/list/fsck |
| USB (Core, xHCI, EHCI, HID) | **Partially Implemented** | xHCI Command/Event rings, EHCI Async QH/qTD, HID poll |
| ACPI Power Management | **Implemented** | FADT S5 shutdown, reboot, sleep states |
| TTY & Job Control | **Implemented** | Canonical/raw modes, `fg_pgid`, Ctrl-C/Z/\\ signals |
| POSIX Signals | **Partially Implemented** | `sigset_t` masks, `sigprocmask`, `kill_pgid`, `signal_send` |
| Networking Stack | **Planned** | VirtIO-net, Ethernet, ARP, IPv4, UDP/TCP |
| AArch64 / RISC-V 64 | **Scaffold Only** | Boot entry in Zig; MMU/interrupts pending |
