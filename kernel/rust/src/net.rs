// kernel/rust/src/net.rs: networking device/stack glue (bswap16, bswap32, ip_checksum).
use core::ffi::c_void;
use core::ptr::{addr_of, addr_of_mut, read_unaligned, write_unaligned};

const MAX_NET_DEV: usize = 4;
const MAX_ARP: usize = 16;
const MAX_SOCKETS: usize = 32;

const ETH_TYPE_ARP: u16 = 0x0806;
const ETH_TYPE_IPV4: u16 = 0x0800;
const IP_PROTO_ICMP: u8 = 1;
const IP_PROTO_TCP: u8 = 6;
const IP_PROTO_UDP: u8 = 17;
const AF_INET: i32 = 2;
const SOCK_STREAM: i32 = 1;
const SOCK_DGRAM: i32 = 2;

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct EthHdr {
    dst: [u8; 6],
    src: [u8; 6],
    ethertype: u16,
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct ArpPkt {
    htype: u16,
    ptype: u16,
    hlen: u8,
    plen: u8,
    oper: u16,
    sha: [u8; 6],
    spa: u32,
    tha: [u8; 6],
    tpa: u32,
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct Ipv4Hdr {
    ver_ihl: u8,
    tos: u8,
    total_len: u16,
    id: u16,
    frag_off: u16,
    ttl: u8,
    proto: u8,
    checksum: u16,
    src_ip: u32,
    dst_ip: u32,
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct UdpHdr {
    src_port: u16,
    dst_port: u16,
    len: u16,
    checksum: u16,
}

#[repr(C, packed)]
#[derive(Copy, Clone)]
struct TcpHdr {
    src_port: u16,
    dst_port: u16,
    seq: u32,
    ack: u32,
    data_off: u8,
    flags: u8,
    window: u16,
    checksum: u16,
    urgent: u16,
}

#[repr(C)]
pub struct NetDev {
    pub name: [u8; 16],
    pub mac: [u8; 6],
    pub ip: u32,
    pub netmask: u32,
    pub gateway: u32,
    pub send: Option<unsafe extern "C" fn(*mut NetDev, *const c_void, u16) -> i32>,
    pub poll: Option<unsafe extern "C" fn(*mut NetDev)>,
    pub priv_data: *mut c_void,
}

#[derive(Copy, Clone)]
struct ArpEnt {
    ip: u32,
    mac: [u8; 6],
    valid: bool,
}

#[derive(Copy, Clone)]
struct Sock {
    used: bool,
    sock_type: i32,
    local_ip: u32,
    local_port: u16,
    remote_ip: u32,
    remote_port: u16,
    rx_buf: [u8; 1500],
    rx_len: u16,
    rx_src_ip: u32,
    rx_src_port: u16,
}

static mut NET_DEVS: [*mut NetDev; MAX_NET_DEV] = [core::ptr::null_mut(); MAX_NET_DEV];
static mut NET_DEV_COUNT: i32 = 0;
static mut ARP_TABLE: [ArpEnt; MAX_ARP] = [ArpEnt {
    ip: 0,
    mac: [0; 6],
    valid: false,
}; MAX_ARP];
static mut SOCKETS: [Sock; MAX_SOCKETS] = [Sock {
    used: false,
    sock_type: 0,
    local_ip: 0,
    local_port: 0,
    remote_ip: 0,
    remote_port: 0,
    rx_buf: [0; 1500],
    rx_len: 0,
    rx_src_ip: 0,
    rx_src_port: 0,
}; MAX_SOCKETS];

#[inline(always)]
fn bswap16(v: u16) -> u16 {
    (v >> 8) | (v << 8)
}

#[inline(always)]
fn bswap32(v: u32) -> u32 {
    ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) | ((v >> 8) & 0xFF00) | ((v >> 24) & 0xFF)
}

unsafe fn ip_checksum(data: *const c_void, mut len: u16) -> u16 {
    let mut p = data as *const u16;
    let mut sum: u32 = 0;
    while len > 1 {
        sum += read_unaligned(p) as u32;
        p = p.add(1);
        len -= 2;
    }
    if len > 0 {
        sum += *(p as *const u8) as u32;
    }
    while (sum >> 16) != 0 {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    (!sum) as u16
}

#[no_mangle]
pub unsafe extern "C" fn net_register_dev(dev: *mut NetDev) -> i32 {
    if dev.is_null() || NET_DEV_COUNT >= MAX_NET_DEV as i32 {
        return -1;
    }
    NET_DEVS[NET_DEV_COUNT as usize] = dev;
    NET_DEV_COUNT += 1;
    0
}

unsafe fn arp_learn(ip: u32, mac: *const u8) {
    let mut i: usize = 0;
    while i < MAX_ARP {
        if !ARP_TABLE[i].valid || ARP_TABLE[i].ip == ip {
            ARP_TABLE[i].ip = ip;
            let mut k: usize = 0;
            while k < 6 {
                ARP_TABLE[i].mac[k] = *mac.add(k);
                k += 1;
            }
            ARP_TABLE[i].valid = true;
            return;
        }
        i += 1;
    }
}

unsafe fn arp_lookup(ip: u32) -> Option<[u8; 6]> {
    let mut i: usize = 0;
    while i < MAX_ARP {
        if ARP_TABLE[i].valid && ARP_TABLE[i].ip == ip {
            return Some(ARP_TABLE[i].mac);
        }
        i += 1;
    }
    None
}

unsafe fn resolve_dst_mac(dev: *const NetDev, dst_ip: u32) -> [u8; 6] {
    if let Some(mac) = arp_lookup(dst_ip) {
        return mac;
    }
    let gw = (*dev).gateway;
    let mask = (*dev).netmask;
    if mask != 0 && gw != 0 && (dst_ip & mask) != ((*dev).ip & mask) {
        if let Some(mac) = arp_lookup(gw) {
            return mac;
        }
    }
    [0xFFu8; 6]
}

#[no_mangle]
pub unsafe extern "C" fn net_rx_frame(dev: *mut NetDev, frame: *const c_void, len: u16) {
    if dev.is_null() || frame.is_null() || (len as usize) < core::mem::size_of::<EthHdr>() {
        return;
    }
    let eth = frame as *const EthHdr;
    let eth_hdr = read_unaligned(eth);
    let etype = bswap16(eth_hdr.ethertype);
    let payload = (frame as *const u8).add(core::mem::size_of::<EthHdr>());
    let plen = len - core::mem::size_of::<EthHdr>() as u16;

    if etype == ETH_TYPE_ARP && (plen as usize) >= core::mem::size_of::<ArpPkt>() {
        let arp = payload as *const ArpPkt;
        let arp_pkt = read_unaligned(arp);
        arp_learn(bswap32(arp_pkt.spa), arp_pkt.sha.as_ptr());
        if bswap16(arp_pkt.oper) == 1 && bswap32(arp_pkt.tpa) == (*dev).ip {
            if let Some(send) = (*dev).send {
                let mut reply = [0u8; core::mem::size_of::<EthHdr>() + core::mem::size_of::<ArpPkt>()];
                let re = reply.as_mut_ptr() as *mut EthHdr;
                let ra = reply.as_mut_ptr().add(core::mem::size_of::<EthHdr>()) as *mut ArpPkt;
                write_unaligned(addr_of_mut!((*re).dst), eth_hdr.src);
                write_unaligned(addr_of_mut!((*re).src), (*dev).mac);
                write_unaligned(addr_of_mut!((*re).ethertype), bswap16(ETH_TYPE_ARP));
                write_unaligned(addr_of_mut!((*ra).htype), bswap16(1));
                write_unaligned(addr_of_mut!((*ra).ptype), bswap16(ETH_TYPE_IPV4));
                write_unaligned(addr_of_mut!((*ra).hlen), 6u8);
                write_unaligned(addr_of_mut!((*ra).plen), 4u8);
                write_unaligned(addr_of_mut!((*ra).oper), bswap16(2));
                write_unaligned(addr_of_mut!((*ra).sha), (*dev).mac);
                write_unaligned(addr_of_mut!((*ra).tha), arp_pkt.sha);
                write_unaligned(addr_of_mut!((*ra).spa), bswap32((*dev).ip));
                write_unaligned(addr_of_mut!((*ra).tpa), arp_pkt.spa);
                send(dev, reply.as_ptr() as *const c_void, reply.len() as u16);
            }
        }
    } else if etype == ETH_TYPE_IPV4 && (plen as usize) >= core::mem::size_of::<Ipv4Hdr>() {
        let ip = payload as *const Ipv4Hdr;
        let ihl = (read_unaligned(addr_of!((*ip).ver_ihl)) & 0xF) as u16 * 4;
        if (ihl as usize) < core::mem::size_of::<Ipv4Hdr>() || plen < ihl {
            return;
        }
        let l4 = payload.add(ihl as usize);
        let l4_len = plen - ihl;
        let proto = read_unaligned(addr_of!((*ip).proto));
        let src_ip = bswap32(read_unaligned(addr_of!((*ip).src_ip)));
        if proto == IP_PROTO_ICMP && l4_len >= 8 && *l4 == 8 {
            /* ICMP Echo Request -> Echo Reply */
            let reply_len = if l4_len <= 1480 { l4_len } else { 1480 };
            let mut reply = [0u8; 1480];
            let mut k: u16 = 0;
            while k < reply_len {
                reply[k as usize] = *l4.add(k as usize);
                k += 1;
            }
            reply[0] = 0; /* Echo Reply */
            reply[2] = 0;
            reply[3] = 0;
            let csum = ip_checksum(reply.as_ptr() as *const c_void, reply_len);
            let cbytes = csum.to_ne_bytes();
            reply[2] = cbytes[0];
            reply[3] = cbytes[1];
            let _ = net_ipv4_send(dev, src_ip, IP_PROTO_ICMP, reply.as_ptr() as *const c_void, reply_len);
        } else if proto == IP_PROTO_UDP
            && (l4_len as usize) >= core::mem::size_of::<UdpHdr>()
        {
            let udp = l4 as *const UdpHdr;
            let dport = bswap16(read_unaligned(addr_of!((*udp).dst_port)));
            let sport = bswap16(read_unaligned(addr_of!((*udp).src_port)));
            let ulen = l4_len - core::mem::size_of::<UdpHdr>() as u16;
            let mut i: usize = 0;
            while i < MAX_SOCKETS {
                if SOCKETS[i].used && SOCKETS[i].sock_type == SOCK_DGRAM && SOCKETS[i].local_port == dport {
                    let copy = if (ulen as usize) < SOCKETS[i].rx_buf.len() {
                        ulen
                    } else {
                        SOCKETS[i].rx_buf.len() as u16
                    };
                    let mut k: u16 = 0;
                    while k < copy {
                        SOCKETS[i].rx_buf[k as usize] = *l4.add(core::mem::size_of::<UdpHdr>() + k as usize);
                        k += 1;
                    }
                    SOCKETS[i].rx_len = copy;
                    SOCKETS[i].rx_src_ip = bswap32(read_unaligned(addr_of!((*ip).src_ip)));
                    SOCKETS[i].rx_src_port = sport;
                    break;
                }
                i += 1;
            }
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn net_ipv4_send(
    dev: *mut NetDev,
    dst_ip: u32,
    proto: u8,
    payload: *const c_void,
    len: u16,
) -> i32 {
    if dev.is_null() || (*dev).send.is_none() || len > 1480 {
        return -1;
    }
    let send = (*dev).send.unwrap();
    let mut frame = [0u8; 1518];
    let eth = frame.as_mut_ptr() as *mut EthHdr;
    let ip = frame.as_mut_ptr().add(core::mem::size_of::<EthHdr>()) as *mut Ipv4Hdr;
    let dst_mac = resolve_dst_mac(dev, dst_ip);
    write_unaligned(addr_of_mut!((*eth).dst), dst_mac);
    write_unaligned(addr_of_mut!((*eth).src), (*dev).mac);
    write_unaligned(addr_of_mut!((*eth).ethertype), bswap16(ETH_TYPE_IPV4));

    write_unaligned(addr_of_mut!((*ip).ver_ihl), 0x45u8);
    write_unaligned(addr_of_mut!((*ip).tos), 0u8);
    write_unaligned(
        addr_of_mut!((*ip).total_len),
        bswap16(core::mem::size_of::<Ipv4Hdr>() as u16 + len),
    );
    write_unaligned(addr_of_mut!((*ip).id), 0);
    write_unaligned(addr_of_mut!((*ip).frag_off), 0);
    write_unaligned(addr_of_mut!((*ip).ttl), 64u8);
    write_unaligned(addr_of_mut!((*ip).proto), proto);
    write_unaligned(addr_of_mut!((*ip).checksum), 0);
    write_unaligned(addr_of_mut!((*ip).src_ip), bswap32((*dev).ip));
    write_unaligned(addr_of_mut!((*ip).dst_ip), bswap32(dst_ip));
    write_unaligned(
        addr_of_mut!((*ip).checksum),
        ip_checksum(ip as *const c_void, core::mem::size_of::<Ipv4Hdr>() as u16),
    );

    let src = payload as *const u8;
    let dst = frame
        .as_mut_ptr()
        .add(core::mem::size_of::<EthHdr>() + core::mem::size_of::<Ipv4Hdr>());
    let mut i: usize = 0;
    while i < len as usize {
        *dst.add(i) = *src.add(i);
        i += 1;
    }
    send(
        dev,
        frame.as_ptr() as *const c_void,
        (core::mem::size_of::<EthHdr>() + core::mem::size_of::<Ipv4Hdr>() + len as usize) as u16,
    )
}

#[no_mangle]
pub unsafe extern "C" fn net_udp_send(
    dev: *mut NetDev,
    dst_ip: u32,
    src_port: u16,
    dst_port: u16,
    data: *const c_void,
    len: u16,
) -> i32 {
    if len > 1472 {
        return -1;
    }
    let mut buf = [0u8; 1480];
    let udp = buf.as_mut_ptr() as *mut UdpHdr;
    write_unaligned(addr_of_mut!((*udp).src_port), bswap16(src_port));
    write_unaligned(addr_of_mut!((*udp).dst_port), bswap16(dst_port));
    write_unaligned(addr_of_mut!((*udp).len), bswap16(core::mem::size_of::<UdpHdr>() as u16 + len));
    write_unaligned(addr_of_mut!((*udp).checksum), 0);
    let s = data as *const u8;
    let mut i: u16 = 0;
    while i < len {
        buf[core::mem::size_of::<UdpHdr>() + i as usize] = *s.add(i as usize);
        i += 1;
    }
    net_ipv4_send(
        dev,
        dst_ip,
        IP_PROTO_UDP,
        buf.as_ptr() as *const c_void,
        core::mem::size_of::<UdpHdr>() as u16 + len,
    )
}

#[no_mangle]
pub unsafe extern "C" fn net_tcp_send(
    dev: *mut NetDev,
    dst_ip: u32,
    src_port: u16,
    dst_port: u16,
    flags: u8,
    data: *const c_void,
    len: u16,
) -> i32 {
    if len > 1460 {
        return -1;
    }
    let mut buf = [0u8; 1480];
    let tcp = buf.as_mut_ptr() as *mut TcpHdr;
    let mut i: usize = 0;
    while i < core::mem::size_of::<TcpHdr>() {
        buf[i] = 0;
        i += 1;
    }
    write_unaligned(addr_of_mut!((*tcp).src_port), bswap16(src_port));
    write_unaligned(addr_of_mut!((*tcp).dst_port), bswap16(dst_port));
    write_unaligned(addr_of_mut!((*tcp).data_off), 5u8 << 4);
    write_unaligned(addr_of_mut!((*tcp).flags), flags);
    write_unaligned(addr_of_mut!((*tcp).window), bswap16(4096));
    let s = data as *const u8;
    i = 0;
    while i < len as usize {
        buf[core::mem::size_of::<TcpHdr>() + i] = *s.add(i);
        i += 1;
    }
    net_ipv4_send(
        dev,
        dst_ip,
        IP_PROTO_TCP,
        buf.as_ptr() as *const c_void,
        core::mem::size_of::<TcpHdr>() as u16 + len,
    )
}

#[no_mangle]
pub unsafe extern "C" fn qnu_socket(domain: i32, sock_type: i32, _protocol: i32) -> i32 {
    if domain != AF_INET || (sock_type != SOCK_STREAM && sock_type != SOCK_DGRAM) {
        return -1;
    }
    let mut i: usize = 0;
    while i < MAX_SOCKETS {
        if !SOCKETS[i].used {
            SOCKETS[i].used = true;
            SOCKETS[i].sock_type = sock_type;
            SOCKETS[i].local_ip = 0;
            SOCKETS[i].local_port = 0;
            SOCKETS[i].remote_ip = 0;
            SOCKETS[i].remote_port = 0;
            SOCKETS[i].rx_len = 0;
            return i as i32;
        }
        i += 1;
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn qnu_bind(fd: i32, ip: u32, port: u16) -> i32 {
    if fd < 0 || fd >= MAX_SOCKETS as i32 || !SOCKETS[fd as usize].used {
        return -1;
    }
    SOCKETS[fd as usize].local_ip = ip;
    SOCKETS[fd as usize].local_port = port;
    0
}

#[no_mangle]
pub unsafe extern "C" fn qnu_connect(fd: i32, ip: u32, port: u16) -> i32 {
    if fd < 0 || fd >= MAX_SOCKETS as i32 || !SOCKETS[fd as usize].used {
        return -1;
    }
    SOCKETS[fd as usize].remote_ip = ip;
    SOCKETS[fd as usize].remote_port = port;
    0
}

#[no_mangle]
pub unsafe extern "C" fn qnu_sendto(
    fd: i32,
    buf: *const c_void,
    len: u16,
    dst_ip: u32,
    dst_port: u16,
) -> i32 {
    if fd < 0 || fd >= MAX_SOCKETS as i32 || !SOCKETS[fd as usize].used || NET_DEV_COUNT == 0 {
        return -1;
    }
    let dev = NET_DEVS[0];
    if SOCKETS[fd as usize].sock_type == SOCK_DGRAM {
        return net_udp_send(dev, dst_ip, SOCKETS[fd as usize].local_port, dst_port, buf, len);
    }
    net_tcp_send(
        dev,
        dst_ip,
        SOCKETS[fd as usize].local_port,
        dst_port,
        0x18,
        buf,
        len,
    )
}

#[no_mangle]
pub unsafe extern "C" fn qnu_recvfrom(
    fd: i32,
    buf: *mut c_void,
    max_len: u16,
    src_ip: *mut u32,
    src_port: *mut u16,
) -> i32 {
    if fd < 0 || fd >= MAX_SOCKETS as i32 || !SOCKETS[fd as usize].used || buf.is_null() {
        return -1;
    }
    if SOCKETS[fd as usize].rx_len == 0 {
        return 0;
    }
    let n = if SOCKETS[fd as usize].rx_len < max_len {
        SOCKETS[fd as usize].rx_len
    } else {
        max_len
    };
    let dst = buf as *mut u8;
    let mut i: u16 = 0;
    while i < n {
        *dst.add(i as usize) = SOCKETS[fd as usize].rx_buf[i as usize];
        i += 1;
    }
    if !src_ip.is_null() {
        *src_ip = SOCKETS[fd as usize].rx_src_ip;
    }
    if !src_port.is_null() {
        *src_port = SOCKETS[fd as usize].rx_src_port;
    }
    SOCKETS[fd as usize].rx_len = 0;
    n as i32
}

#[no_mangle]
pub unsafe extern "C" fn qnu_close(fd: i32) -> i32 {
    if fd < 0 || fd >= MAX_SOCKETS as i32 || !SOCKETS[fd as usize].used {
        return -1;
    }
    SOCKETS[fd as usize].used = false;
    0
}

/* Linux-style network device counters and ARP resolution helper */
static mut RX_PACKETS: u64 = 0;
static mut TX_PACKETS: u64 = 0;
static mut RX_BYTES: u64 = 0;
static mut TX_BYTES: u64 = 0;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct NetStats {
    pub rx_packets: u64,
    pub tx_packets: u64,
    pub rx_bytes: u64,
    pub tx_bytes: u64,
}

#[no_mangle]
pub unsafe extern "C" fn net_stats_record_rx(bytes: u64) {
    RX_PACKETS = RX_PACKETS.wrapping_add(1);
    RX_BYTES = RX_BYTES.wrapping_add(bytes);
}

#[no_mangle]
pub unsafe extern "C" fn net_stats_record_tx(bytes: u64) {
    TX_PACKETS = TX_PACKETS.wrapping_add(1);
    TX_BYTES = TX_BYTES.wrapping_add(bytes);
}

#[no_mangle]
pub unsafe extern "C" fn net_get_stats(out: *mut NetStats) {
    if out.is_null() {
        return;
    }
    (*out).rx_packets = RX_PACKETS;
    (*out).tx_packets = TX_PACKETS;
    (*out).rx_bytes = RX_BYTES;
    (*out).tx_bytes = TX_BYTES;
}

#[no_mangle]
pub unsafe extern "C" fn net_arp_request(dev: *mut NetDev, target_ip: u32) -> i32 {
    if dev.is_null() || (*dev).send.is_none() {
        return -1;
    }
    let send = (*dev).send.unwrap();
    let mut pkt = [0u8; core::mem::size_of::<EthHdr>() + core::mem::size_of::<ArpPkt>()];
    let eth = pkt.as_mut_ptr() as *mut EthHdr;
    let arp = pkt.as_mut_ptr().add(core::mem::size_of::<EthHdr>()) as *mut ArpPkt;

    write_unaligned(addr_of_mut!((*eth).dst), [0xFFu8; 6]);
    write_unaligned(addr_of_mut!((*eth).src), (*dev).mac);
    write_unaligned(addr_of_mut!((*eth).ethertype), bswap16(ETH_TYPE_ARP));

    write_unaligned(addr_of_mut!((*arp).htype), bswap16(1));
    write_unaligned(addr_of_mut!((*arp).ptype), bswap16(ETH_TYPE_IPV4));
    write_unaligned(addr_of_mut!((*arp).hlen), 6u8);
    write_unaligned(addr_of_mut!((*arp).plen), 4u8);
    write_unaligned(addr_of_mut!((*arp).oper), bswap16(1)); /* ARP Request */
    write_unaligned(addr_of_mut!((*arp).sha), (*dev).mac);
    write_unaligned(addr_of_mut!((*arp).tha), [0u8; 6]);
    write_unaligned(addr_of_mut!((*arp).spa), bswap32((*dev).ip));
    write_unaligned(addr_of_mut!((*arp).tpa), bswap32(target_ip));

    net_stats_record_tx(pkt.len() as u64);
    send(dev, pkt.as_ptr() as *const c_void, pkt.len() as u16)
}

#[no_mangle]
pub unsafe extern "C" fn net_tcp_reset(dev: *mut NetDev, dst_ip: u32, src_port: u16, dst_port: u16) -> i32 {
    /* RST|ACK = 0x14 */
    net_tcp_send(dev, dst_ip, src_port, dst_port, 0x14, core::ptr::null(), 0)
}
