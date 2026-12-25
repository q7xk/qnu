// kernel/rust/src/disk.rs: defines disk_init.
extern "C" {
    fn log_printf(fmt: *const u8, ...);
    fn pci_storage_dump();
    fn blk_count() -> i32;
}

/* AHCI / NVMe / virtio-blk drivers are Rust modules and are initialised by
 * kmain before this summary. The old "not implemented yet" scaffold is gone. */
#[no_mangle]
pub unsafe extern "C" fn disk_init() {
    pci_storage_dump();
    let n = blk_count();
    log_printf(
        b"[OK] Storage ready: %d block device(s) (Rust AHCI/NVMe/virtio-blk)\n\0".as_ptr(),
        n,
    );
}
