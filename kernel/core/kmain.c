#include <qnu/types.h>
#include <qnu/log.h>
#include <qnu/boot.h>
#include <qnu/console.h>
#include <qnu/serial.h>
#include <qnu/arch.h>
#include <qnu/mm.h>
#include <qnu/sched.h>
#include <qnu/hal.h>
#include <qnu/panic.h>
#include <qnu/acpi.h>
#include <qnu/cpu.h>
#include <qnu/lapic.h>
#include <qnu/shell.h>
#include <qnu/pci.h>
#include <qnu/ioapic.h>
#include <qnu/vfs.h>
#include <qnu/syscall.h>
#include <qnu/proc.h>

void boot_init(void);
void pic_eoi(u8 irq);
void pic_clear_mask(u8 irq);
void irq_register(u8 irq, void (*handler)(void));
void keyboard_init(void);
u64 pit_get_ticks(void);

/* Rust component */
extern void rust_kernel_init(void);
/* Zig component */
extern void zig_kernel_init(void);

static void kernel_idle(void *arg) {
    (void)arg;
    /* Kernel task that runs whenever no user process is scheduled. */
    for (;;) {
        shell_poll();
        __asm__ volatile ("hlt");
    }
}

void kmain(void) {
    boot_init();
    const struct qnu_boot_info *bi = boot_info_get();

    log_init();
    console_init(bi->fb_addr, bi->fb_width, bi->fb_height, bi->fb_pitch, bi->fb_bpp);
    { extern void tty_init(void); tty_init(); }

    log_write("QNU Kernel 0.1\n");
    log_write("Independent Operating System Kernel\n\n");
    log_write("Architecture: x86_64\n");
    log_write("Boot: UEFI/BIOS (Limine)\n");
    log_write("Kernel: Modular Monolithic\n\n");

    arch_cpu_init();
    log_write("[C] Core initialized\n");

    /* ASM CPU environment is set up during boot; confirm */
    log_write("[ASM] CPU environment initialized\n");

    rust_kernel_init();
    zig_kernel_init();

    pmm_init();
    vmm_init();
    heap_init();
    log_ok("Memory manager initialized");

    cpu_info_init();
    acpi_init();
    lapic_init();
    ioapic_init();
    pci_init();
    { extern void smp_init(void); smp_init(); }
    { extern void modules_init(void); modules_init(); }
    { extern void blk_init(void); extern void ramdisk_init(void); blk_init(); ramdisk_init(); }
    { extern void virtio_blk_init(void); virtio_blk_init(); }
    { extern void ahci_init(void); ahci_init(); }
    { extern void nvme_init(void); nvme_init(); }
    { extern void disk_init(void); disk_init(); }
    { extern void usb_init(void); usb_init(); }
    vfs_init();
    /* Persistent root: if a FAT32 volume exists on a real block
     * device, materialize it into / (files stay FAT-backed and
     * write through — see vfs.rs). RAMFS boot files below merge in
     * afterwards; the RAM disk (ram0) is intentionally skipped. */
    {
        extern int part_scan_gpt(const char*, void*, int);
        extern int part_scan_mbr(const char*, void*, int);
        extern int fat32_list_root(const char*, unsigned long long, char (*)[64], int);
        extern int vfs_mount_fat32(const char*, unsigned long long, const char*);
        const char *cands[] = {"sata0", "sata1", "vda", "vd0"};
        int mounted = 0;
        typedef struct { unsigned long long first_lba, sectors; unsigned int type; _Bool gpt; } part_t;
        for (unsigned ci = 0; ci < sizeof(cands)/sizeof(cands[0]) && !mounted; ci++) {
            const char *blk = cands[ci];
            part_t parts[4];
            unsigned long long lba = 0;
            int found = 0;
            int np = part_scan_gpt(blk, parts, 4);
            if (np <= 0) np = part_scan_mbr(blk, parts, 4);
            for (int pi = 0; pi < np && pi < 4; pi++) {
                if (parts[pi].type == 0x0B || parts[pi].type == 0x0C) { lba = parts[pi].first_lba; found = 1; break; }
            }
            if (!found && np > 0) { lba = parts[0].first_lba; found = 1; }
            if (!found) {
                char names[1][64];
                if (fat32_list_root(blk, 0, names, 1) >= 0) { lba = 0; found = 1; }
            }
            if (found) {
                int n = vfs_mount_fat32(blk, lba, "/");
                if (n >= 0) {
                    log_printf("[FAT] persistent root from %s lba=%lu (%d files)\n", blk, lba, n);
                    mounted = 1;
                }
            }
        }
        if (!mounted) log_write("[FAT] no FAT32 root volume found, RAMFS root\n");
    }
    vfs_mkdir("/home");
    vfs_subvol_create("/home/kullanici");
    vfs_create("/home/kullanici/readme.txt", VFS_FILE);
    vfs_write(vfs_lookup("/home/kullanici/readme.txt"), 0, "QNU btrfs-like ramfs\n", 21);
    vfs_create("/hello.txt", VFS_FILE);
    vfs_write(vfs_lookup("/hello.txt"), 0, "Hello from QNU ramfs\n", 21);
    { extern void userland_install(void); userland_install(); }
    vfs_mkdir("/dev");
    { vfs_node_t*n=vfs_create("/dev/null",VFS_FILE); if(n){ n->flags|=VFS_DEV; n->mode = (n->type==VFS_DIR ? 0040755 : 0020666); } }
    { vfs_node_t*n=vfs_create("/dev/zero",VFS_FILE); if(n){ n->flags|=VFS_DEV; n->mode = (n->type==VFS_DIR ? 0040755 : 0020666); } }
    { vfs_node_t*n=vfs_create("/dev/console",VFS_FILE); if(n){ n->flags|=VFS_DEV; n->mode = (n->type==VFS_DIR ? 0040755 : 0020666); } }
    { vfs_node_t*n=vfs_create("/dev/tty",VFS_FILE); if(n){ n->flags|=VFS_DEV; n->mode = 0020666; } }
    { vfs_node_t*n=vfs_create("/proc",VFS_DIR); if(n){ n->flags|=VFS_DEV; n->mode = (n->type==VFS_DIR ? 0040755 : 0020666); } }
    { vfs_node_t*n=vfs_create("/proc/version",VFS_FILE); if(n){ const char*s="QNU version 0.1\n"; vfs_write(n,0,s,18); } }
    { vfs_node_t*n=vfs_create("/proc/cpuinfo",VFS_FILE); if(n){ const char*s="processor: 0\narch: x86_64\n"; vfs_write(n,0,s,26); } }
    { vfs_node_t*n=vfs_create("/proc/meminfo",VFS_FILE); if(n){ const char*s="MemTotal: available\n"; vfs_write(n,0,s,20); } }
    proc_init();
    syscall_init();

    interrupts_init();
    log_ok("Interrupt manager initialized");

    pit_init(100);
    pic_clear_mask(0);
    pic_clear_mask(1);
    pic_clear_mask(4); /* COM1 serial RX */
    keyboard_init();
    log_ok("Timer initialized");

    sched_init();
    sched_create_kernel_thread("idle", kernel_idle, NULL);

    log_write("\nQNU: Kernel initialized successfully.\n");

    shell_init();
    hal_irq_enable();
    lapic_timer_init(100);
    /* PIT IRQ0 remains the scheduler tick source: it is routed through the
       IOAPIC and acknowledged in irq_handler. LAPIC timer stays available. */
    /* The 8259 PIC is left enabled so the PIT tick keeps reaching the CPU. */

    /* Hands control to the scheduler; never returns. */
    sched_start();
}
