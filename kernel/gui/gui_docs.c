// kernel/gui/gui_docs.c: QNU documentation viewer chapters matching the official structure.
#include <qnu/gui.h>

static const doc_chapter_t DOCS[] = {
    {
        .title = "Welcome to QNU",
        .category = "Introduction",
        .lines = {
            "# Welcome to QNU.",
            "A different foundation. A new computing experience.",
            "",
            "QNU is an independent operating system kernel built from",
            "scratch in C11, Rust (no_std), and Zig. It is not a Linux",
            "distribution, a Windows clone, or a macOS clone.",
            "",
            "> Design language: #101114 base, #181A20 surfaces, #A5B4FC",
            "> primary accent, and #A78BFA secondary accent.",
            "",
            "## Core Principles",
            "- Fast, lightweight, and predictable kernel architecture",
            "- Minimalist, precision-crafted visual interface",
            "- Honest controls with real hardware & ACPI integration",
            "- Multi-language kernel safety (Rust no_std + Zig + C11)",
        },
        .line_count = 15
    },
    {
        .title = "Getting Started",
        .category = "Onboarding",
        .lines = {
            "# Getting Started",
            "Use the compact top panel or Welcome screen to navigate.",
            "",
            "## Quick Controls",
            "- Press 1 / 2 / 3 on Welcome to open Settings, Docs, Term",
            "- Press Tab or click 'QNU' (top-left) to open Launcher",
            "- Inside any app: click '<' (top-left) or press Esc",
            "- Top-right panel: Network, Bluetooth, Power, Clock",
            "",
            "## First Steps",
            "$ help              Explore built-in qnu-shell commands",
            "$ uname -a          Verify kernel version & architecture",
            "$ pci               Inspect detected hardware devices",
            "$ mem               Check physical & heap memory usage",
        },
        .line_count = 14
    },
    {
        .title = "System Architecture",
        .category = "Internals",
        .lines = {
            "# System Architecture",
            "QNU links C11, Rust (no_std), and Zig into one ELF64 image.",
            "",
            "## C11 Core (kernel/core, drivers, sched, gui)",
            "- Limine handoff, ELF64 loader, process lifecycle, shell",
            "- Preemptive round-robin scheduler (PIT 100 Hz tick)",
            "- QNU graphical shell, launcher, docs & settings UI",
            "- Console scrollback ring buffer (128 x 256 lines)",
            "",
            "## Rust no_std (kernel/rust/src)",
            "- Double-buffered 32-bit ARGB compositor (gfx.rs)",
            "- PS/2 keyboard (8 layouts) & pixel mouse (IRQ12)",
            "- ACPI parser & FADT S5 power management (acpi_pm.rs)",
            "- PCI enumeration, RTC clock, AHCI/NVMe/VirtIO-blk, VFS",
            "",
            "## Zig Freestanding (kernel/arch/x86_64, mm)",
            "- Entry point (kmain.zig), syscall dispatch, PMM/VMM/Heap",
            "- Naked-asm GDT/TSS, IDT/ISR/IRQ stubs, context switch",
        },
        .line_count = 18
    },
    {
        .title = "Commands",
        .category = "Terminal",
        .lines = {
            "# Built-in Commands (qnu-shell)",
            "The native QNU Terminal supports multiple tabs and mouse.",
            "",
            "## System & Hardware",
            "$ help              List all available shell builtins",
            "$ uname -a          Print OS name & architecture",
            "$ version           Print QNU version string",
            "$ cpu / pci / acpi  Show CPU, PCI, and ACPI details",
            "$ date / uptime     Show RTC clock and uptime seconds",
            "$ mem / free / heap Inspect memory allocator usage",
            "",
            "## Files & Storage",
            "$ ls / cd / pwd     Browse the RAMFS / VFS tree",
            "$ cat / echo / rm   Read, print, and remove files",
            "$ mkdir / touch / cp / mv",
            "$ subvol / snap     Copy-on-write RAMFS subvolumes",
            "$ mount / umount    Manage FAT32 block mounts",
            "",
            "## Input & Power",
            "$ layout [0-7]      Switch active PS/2 keyboard layout",
            "$ clear             Clear active terminal scrollback",
            "$ reboot / poweroff Trigger ACPI reset or S5 shutdown",
        },
        .line_count = 22
    },
    {
        .title = "Configuration",
        .category = "Settings",
        .lines = {
            "# System Configuration",
            "Open Settings to configure QNU live without rebooting.",
            "",
            "- Appearance: Accent palette (#A5B4FC / #A78BFA / Mono)",
            "- Display: Resolution info, brightness, smooth animations",
            "- Sound: Hardware audio status indicator",
            "- Network: Real PCI Ethernet & Wi-Fi controller detection",
            "- Bluetooth: Real PCI HCI controller detection",
            "- Keyboard: 8 layouts (US, TRQ, TRF, DE, FR, GB, ES, IT)",
            "- Mouse: Live pixel coordinates & button telemetry",
            "- Power: Direct ACPI Shut Down & Restart actions",
            "- Language & Region: EN/TR/DE/FR/ES, UTC offset, 24h/12h",
            "- About QNU: Version, RAM, CPU, PCI, and uptime",
        },
        .line_count = 13
    },
    {
        .title = "Development",
        .category = "Engineering",
        .lines = {
            "# Development Documentation",
            "QNU is released under the Mozilla Public License 2.0.",
            "",
            "## Building from Source",
            "$ make ARCH=x86_64                    # build qnu.elf",
            "$ make ARCH=x86_64 build/x86_64/qnu.img # UEFI image",
            "$ make ARCH=x86_64 build/x86_64/qnu.iso # BIOS/UEFI ISO",
            "",
            "## Repository Layout",
            "- kernel/core/      Boot, kmain, proc, shell, syscalls",
            "- kernel/gui/       QNU UI, launcher, docs, plymouth",
            "- kernel/rust/src/  Safe drivers, VFS, gfx, input, ACPI",
            "- kernel/mm/        PMM, VMM, and free-list heap (Zig)",
            "- kernel/arch/      Architecture stubs (x86_64 primary)",
            "",
            "> Primary target: x86_64 via Limine (UEFI/BIOS).",
        },
        .line_count = 16
    },
};

u32 gui_docs_count(void) {
    return (u32)(sizeof(DOCS) / sizeof(DOCS[0]));
}

const doc_chapter_t *gui_docs_get(u32 idx) {
    if (idx >= gui_docs_count()) return &DOCS[0];
    return &DOCS[idx];
}
