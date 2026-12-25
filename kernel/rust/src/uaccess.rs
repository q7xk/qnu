// kernel/rust/src/uaccess.rs: defines qnu_user_range_ok.
extern "C" {
    fn vmm_current_cr3() -> u64;
    fn vmm_range_ok(cr3: u64, addr: u64, len: u64, need: u64) -> bool;
}

#[no_mangle]
pub unsafe extern "C" fn qnu_user_range_ok(p: *const core::ffi::c_void, len: u64, need: u64) -> bool {
    let addr = p as u64;
    if len == 0 {
        return true;
    }
    let user_limit: u64 = 0x0000_8000_0000_0000;
    if addr >= user_limit {
        return false;
    }
    let end = addr.wrapping_add(len);
    if end < addr || end > user_limit {
        return false;
    }
    vmm_range_ok(vmm_current_cr3(), addr, len, need)
}
