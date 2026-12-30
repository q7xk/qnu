//! Linux 1.0 fs/nfs/* equivalent: NFS mount table & RPC header helper.
pub const NFS_MAX_MOUNTS: usize = 8;

#[derive(Copy, Clone)]
struct NfsMount {
    used: bool,
    server_ip: u32,
    port: u16,
    export_path: [u8; 64],
}

const EMPTY_MOUNT: NfsMount = NfsMount {
    used: false,
    server_ip: 0,
    port: 2049,
    export_path: [0u8; 64],
};

static mut NFS_MOUNTS: [NfsMount; NFS_MAX_MOUNTS] = [EMPTY_MOUNT; NFS_MAX_MOUNTS];

#[no_mangle]
pub unsafe extern "C" fn nfs_mount(server_ip: u32, port: u16, export: *const u8) -> i32 {
    let mut i = 0;
    while i < NFS_MAX_MOUNTS {
        if !NFS_MOUNTS[i].used {
            let m = &mut NFS_MOUNTS[i];
            m.used = true;
            m.server_ip = server_ip;
            m.port = if port == 0 { 2049 } else { port };
            if !export.is_null() {
                let mut k = 0;
                while k < 63 && *export.add(k) != 0 {
                    m.export_path[k] = *export.add(k);
                    k += 1;
                }
                m.export_path[k] = 0;
            }
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn nfs_umount(id: i32) -> i32 {
    if id < 0 || id >= NFS_MAX_MOUNTS as i32 || !NFS_MOUNTS[id as usize].used {
        return -22;
    }
    NFS_MOUNTS[id as usize] = EMPTY_MOUNT;
    0
}
