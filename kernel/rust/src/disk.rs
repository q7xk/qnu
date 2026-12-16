extern "C" {
    fn log_write(s: *const u8);
    fn pci_storage_dump();
}

#[no_mangle]
pub unsafe extern "C" fn disk_init() {
    log_write(b"[DISK] storage scan (scaffold)\n\0".as_ptr());
    pci_storage_dump();
    log_write(b"[DISK] AHCI/NVMe/virtio-blk drivers: not implemented yet\n\0".as_ptr());
}
