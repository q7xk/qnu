//! Linux 1.0 fs/isofs/* equivalent: ISO-9660 Primary Volume Descriptor probe.
#[no_mangle]
pub unsafe extern "C" fn isofs_probe_pvd(pvd: *const u8, len: usize) -> i32 {
    if pvd.is_null() || len < 8 {
        return -22;
    }
    /* Standard Identifier at offset 1..6 must be "CD001" */
    if *pvd.add(0) == 1
        && *pvd.add(1) == b'C'
        && *pvd.add(2) == b'D'
        && *pvd.add(3) == b'0'
        && *pvd.add(4) == b'0'
        && *pvd.add(5) == b'1'
    {
        0
    } else {
        -1
    }
}
