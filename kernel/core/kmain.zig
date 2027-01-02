// kernel/core/kmain.zig: Zig kernel entry point and init sequence with Plymouth splash & Recovery UI.
const VFS_FILE: u32 = 1;
const VFS_DEV: u32 = 16;

const QnuBootInfo = extern struct {
    memory_map_entries: u64,
    usable_memory: u64,
    total_memory: u64,
    hhdm_offset: u64,
    kernel_phys: u64,
    kernel_virt: u64,
    fb_width: u32,
    fb_height: u32,
    fb_pitch: u32,
    fb_bpp: u32,
    fb_addr: ?*anyopaque,
};

const VfsNode = extern struct {
    name: [64]u8,
    node_type: u32,
    flags: u32,
    size: u64,
    data: ?[*]u8,
    cap: u32,
    checksum: u32,
    parent: ?*VfsNode,
    children: ?*VfsNode,
    next: ?*VfsNode,
    refcount: u32,
};

extern fn boot_init() callconv(.c) void;
extern fn boot_info_get() callconv(.c) *const QnuBootInfo;
extern fn log_init() callconv(.c) void;
extern fn log_write(s: [*:0]const u8) callconv(.c) void;
extern fn log_ok(msg: [*:0]const u8) callconv(.c) void;
extern fn console_init(fb_addr: ?*anyopaque, width: u32, height: u32, pitch: u32, bpp: u32) callconv(.c) void;

extern fn gfx_init() callconv(.c) void;
extern fn plymouth_init() callconv(.c) void;
extern fn plymouth_update(percent: u32, status: [*:0]const u8) callconv(.c) void;
extern fn plymouth_finish() callconv(.c) void;
extern fn plymouth_tick() callconv(.c) void;
extern fn gui_init() callconv(.c) void;
extern fn gui_tick() callconv(.c) void;
extern fn app_layer_init() callconv(.c) void;

extern fn arch_cpu_init() callconv(.c) void;
extern fn interrupts_init() callconv(.c) void;
extern fn pit_init(hz: u32) callconv(.c) void;
extern fn pit_get_ticks() callconv(.c) u64;
extern fn pic_clear_mask(irq: u8) callconv(.c) void;
extern fn keyboard_init() callconv(.c) void;
extern fn mouse_init() callconv(.c) void;
extern fn hal_irq_enable() callconv(.c) void;

extern fn rust_kernel_init() callconv(.c) void;
extern fn zig_kernel_init() callconv(.c) void;

extern fn pmm_init() callconv(.c) void;
extern fn vmm_init() callconv(.c) void;
extern fn heap_init() callconv(.c) void;

extern fn cpu_info_init() callconv(.c) void;
extern fn acpi_init() callconv(.c) void;
extern fn acpi_pm_init() callconv(.c) void;
extern fn lapic_init() callconv(.c) void;
extern fn lapic_timer_init(hz: u32) callconv(.c) void;
extern fn ioapic_init() callconv(.c) void;
extern fn pci_init() callconv(.c) void;
extern fn smp_init() callconv(.c) void;
extern fn modules_init() callconv(.c) void;
extern fn blk_init() callconv(.c) void;
extern fn ramdisk_init() callconv(.c) void;
extern fn virtio_blk_init() callconv(.c) void;
extern fn ahci_init() callconv(.c) void;
extern fn nvme_init() callconv(.c) void;
extern fn disk_init() callconv(.c) void;
extern fn usb_init() callconv(.c) void;

extern fn vfs_init() callconv(.c) void;
extern fn vfs_mkdir(path: [*:0]const u8) callconv(.c) ?*VfsNode;
extern fn vfs_subvol_create(path: [*:0]const u8) callconv(.c) ?*VfsNode;
extern fn vfs_create(path: [*:0]const u8, node_type: u32) callconv(.c) ?*VfsNode;
extern fn vfs_lookup(path: [*:0]const u8) callconv(.c) ?*VfsNode;
extern fn vfs_write(n: ?*VfsNode, off: u64, buf: ?*const anyopaque, len: u64) callconv(.c) c_int;
extern fn userland_install() callconv(.c) void;

extern fn proc_init() callconv(.c) void;
extern fn syscall_init() callconv(.c) void;
extern fn dmesg_init() callconv(.c) void;
extern fn rtc_init() callconv(.c) void;
extern fn random_init() callconv(.c) void;
extern fn procfs_init() callconv(.c) void;
extern fn procfs_refresh() callconv(.c) void;

extern fn sched_init() callconv(.c) void;
extern fn sched_create_kernel_thread(
    name: [*:0]const u8,
    entry: *const fn (?*anyopaque) callconv(.c) void,
    arg: ?*anyopaque,
) callconv(.c) c_int;
extern fn sched_start() callconv(.c) noreturn;

extern fn shell_init() callconv(.c) void;
extern fn shell_poll() callconv(.c) void;

fn kernelIdle(arg: ?*anyopaque) callconv(.c) void {
    _ = arg;
    var last_sec: u64 = 0;
    while (true) {
        const sec = pit_get_ticks() / 100;
        if (sec != last_sec) {
            last_sec = sec;
            procfs_refresh();
        }
        shell_poll();
        plymouth_tick();
        gui_tick();
        asm volatile ("hlt");
    }
}

pub export fn kmain() callconv(.c) noreturn {
    boot_init();
    const bi = boot_info_get();

    log_init();
    console_init(bi.fb_addr, bi.fb_width, bi.fb_height, bi.fb_pitch, bi.fb_bpp);

    log_write("QNU Kernel 0.1\n");
    log_write("Independent Operating System Kernel\n\n");
    log_write("Architecture: x86_64\n");
    log_write("Boot: UEFI/BIOS (Limine)\n");
    log_write("Kernel: Modular Monolithic\n\n");

    arch_cpu_init();
    log_write("[C] Core initialized\n");
    log_write("[ASM] CPU environment initialized\n");

    rust_kernel_init();
    zig_kernel_init();

    pmm_init();
    vmm_init();
    heap_init();
    log_ok("Memory manager initialized");

    // Initialize double-buffered compositor and launch Plymouth boot splash.
    gfx_init();
    plymouth_init();
    plymouth_update(15, "Detecting CPU and ACPI firmware...");

    cpu_info_init();
    acpi_init();
    acpi_pm_init();
    lapic_init();
    ioapic_init();
    plymouth_update(35, "Enumerating PCI devices...");

    pci_init();
    smp_init();
    modules_init();
    plymouth_update(50, "Initializing storage controllers...");

    blk_init();
    ramdisk_init();
    virtio_blk_init();
    ahci_init();
    nvme_init();
    disk_init();
    usb_init();
    plymouth_update(68, "Mounting virtual filesystem...");

    vfs_init();
    _ = vfs_mkdir("/home");
    _ = vfs_subvol_create("/home/kullanici");
    _ = vfs_create("/home/kullanici/readme.txt", VFS_FILE);
    const readme_msg = "QNU btrfs-like ramfs\n";
    _ = vfs_write(vfs_lookup("/home/kullanici/readme.txt"), 0, readme_msg.ptr, readme_msg.len);
    _ = vfs_create("/hello.txt", VFS_FILE);
    const hello_msg = "Hello from QNU ramfs\n";
    _ = vfs_write(vfs_lookup("/hello.txt"), 0, hello_msg.ptr, hello_msg.len);

    _ = vfs_mkdir("/bin");
    userland_install();

    _ = vfs_mkdir("/dev");
    if (vfs_create("/dev/null", VFS_FILE)) |n| n.flags |= VFS_DEV;
    if (vfs_create("/dev/zero", VFS_FILE)) |n| n.flags |= VFS_DEV;
    if (vfs_create("/dev/console", VFS_FILE)) |n| n.flags |= VFS_DEV;
    dmesg_init();
    rtc_init();
    random_init();
    procfs_init();
    plymouth_update(82, "Starting processes & interrupts...");

    proc_init();
    syscall_init();

    interrupts_init();
    log_ok("Interrupt manager initialized");

    pit_init(100);
    pic_clear_mask(0);
    pic_clear_mask(1);
    pic_clear_mask(2);
    pic_clear_mask(12);
    keyboard_init();
    mouse_init();
    log_ok("Timer initialized");
    plymouth_update(94, "Launching QNU Recovery UI...");

    sched_init();
    _ = sched_create_kernel_thread("idle", &kernelIdle, null);

    log_write("\nQNU: Kernel initialized successfully.\n");

    hal_irq_enable();
    lapic_timer_init(100);
    shell_init();
    plymouth_finish();
    gui_init();
    app_layer_init();

    // Hands control to the scheduler; never returns.
    sched_start();
}
