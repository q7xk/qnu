//! Linux 1.0 net/inet/route.c equivalent: IPv4 routing table.
pub const ROUTE_MAX: usize = 16;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct RouteEntry {
    pub valid: bool,
    pub dst: u32,
    pub netmask: u32,
    pub gateway: u32,
    pub metric: u32,
}

const EMPTY_ROUTE: RouteEntry = RouteEntry {
    valid: false,
    dst: 0,
    netmask: 0,
    gateway: 0,
    metric: 0,
};

static mut ROUTES: [RouteEntry; ROUTE_MAX] = [EMPTY_ROUTE; ROUTE_MAX];

#[no_mangle]
pub unsafe extern "C" fn route_add(dst: u32, netmask: u32, gateway: u32, metric: u32) -> i32 {
    let mut i = 0;
    while i < ROUTE_MAX {
        if !ROUTES[i].valid {
            ROUTES[i] = RouteEntry {
                valid: true,
                dst,
                netmask,
                gateway,
                metric,
            };
            return 0;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn route_lookup(ip: u32, out_gateway: *mut u32) -> i32 {
    let mut best_mask: u32 = 0;
    let mut found = false;
    let mut best_gw: u32 = 0;
    let mut i = 0;
    while i < ROUTE_MAX {
        let r = &ROUTES[i];
        if r.valid && (ip & r.netmask) == (r.dst & r.netmask) {
            if !found || r.netmask >= best_mask {
                best_mask = r.netmask;
                best_gw = r.gateway;
                found = true;
            }
        }
        i += 1;
    }
    if found && !out_gateway.is_null() {
        *out_gateway = best_gw;
    }
    if found { 0 } else { -1 }
}

#[no_mangle]
pub unsafe extern "C" fn route_del(dst: u32, netmask: u32) -> i32 {
    let mut i = 0;
    while i < ROUTE_MAX {
        if ROUTES[i].valid && ROUTES[i].dst == dst && ROUTES[i].netmask == netmask {
            ROUTES[i] = EMPTY_ROUTE;
            return 0;
        }
        i += 1;
    }
    -1
}
