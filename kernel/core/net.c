// kernel/core/net.c: networking device/stack glue (bswap16, bswap32, ip_checksum).
#include <qnu/net.h>
#include <qnu/log.h>

#define MAX_NET_DEV 4
#define MAX_ARP     16
#define MAX_SOCKETS 32

typedef struct {
    u32 ip;
    u8 mac[6];
    bool valid;
} arp_ent_t;

typedef struct {
    bool used;
    int type;
    u32 local_ip;
    u16 local_port;
    u32 remote_ip;
    u16 remote_port;
    u8 rx_buf[1500];
    u16 rx_len;
    u32 rx_src_ip;
    u16 rx_src_port;
} sock_t;

static net_dev_t *net_devs[MAX_NET_DEV];
static int net_dev_count = 0;
static arp_ent_t arp_table[MAX_ARP];
static sock_t sockets[MAX_SOCKETS];

static inline u16 bswap16(u16 v) { return (u16)((v >> 8) | (v << 8)); }
static inline u32 bswap32(u32 v) {
    return ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) | ((v >> 8) & 0xFF00) | ((v >> 24) & 0xFF);
}

static u16 ip_checksum(const void *data, u16 len) {
    const u16 *p = (const u16 *)data;
    u32 sum = 0;
    while (len > 1) {
        sum += *p++;
        len -= 2;
    }
    if (len) sum += *(const u8 *)p;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (u16)(~sum);
}

int net_register_dev(net_dev_t *dev) {
    if (!dev || net_dev_count >= MAX_NET_DEV) return -1;
    net_devs[net_dev_count++] = dev;
    return 0;
}

static void arp_learn(u32 ip, const u8 mac[6]) {
    for (int i = 0; i < MAX_ARP; i++) {
        if (!arp_table[i].valid || arp_table[i].ip == ip) {
            arp_table[i].ip = ip;
            for (int k = 0; k < 6; k++) arp_table[i].mac[k] = mac[k];
            arp_table[i].valid = true;
            return;
        }
    }
}

void net_rx_frame(net_dev_t *dev, const void *frame, u16 len) {
    if (!dev || !frame || len < sizeof(eth_hdr_t)) return;
    const eth_hdr_t *eth = (const eth_hdr_t *)frame;
    u16 etype = bswap16(eth->ethertype);
    const u8 *payload = (const u8 *)frame + sizeof(eth_hdr_t);
    u16 plen = (u16)(len - sizeof(eth_hdr_t));

    if (etype == ETH_TYPE_ARP && plen >= sizeof(arp_pkt_t)) {
        const arp_pkt_t *arp = (const arp_pkt_t *)payload;
        arp_learn(bswap32(arp->spa), arp->sha);
        if (bswap16(arp->oper) == 1 && bswap32(arp->tpa) == dev->ip && dev->send) {
            u8 reply[sizeof(eth_hdr_t) + sizeof(arp_pkt_t)];
            eth_hdr_t *re = (eth_hdr_t *)reply;
            arp_pkt_t *ra = (arp_pkt_t *)(reply + sizeof(eth_hdr_t));
            for (int i = 0; i < 6; i++) { re->dst[i] = eth->src[i]; re->src[i] = dev->mac[i]; }
            re->ethertype = bswap16(ETH_TYPE_ARP);
            ra->htype = bswap16(1); ra->ptype = bswap16(ETH_TYPE_IPV4);
            ra->hlen = 6; ra->plen = 4; ra->oper = bswap16(2);
            for (int i = 0; i < 6; i++) { ra->sha[i] = dev->mac[i]; ra->tha[i] = arp->sha[i]; }
            ra->spa = bswap32(dev->ip); ra->tpa = arp->spa;
            dev->send(dev, reply, sizeof(reply));
        }
    } else if (etype == ETH_TYPE_IPV4 && plen >= sizeof(ipv4_hdr_t)) {
        const ipv4_hdr_t *ip = (const ipv4_hdr_t *)payload;
        u16 ihl = (u16)((ip->ver_ihl & 0xF) * 4);
        if (ihl < sizeof(ipv4_hdr_t) || plen < ihl) return;
        const u8 *l4 = payload + ihl;
        u16 l4_len = (u16)(plen - ihl);
        if (ip->proto == IP_PROTO_UDP && l4_len >= sizeof(udp_hdr_t)) {
            const udp_hdr_t *udp = (const udp_hdr_t *)l4;
            u16 dport = bswap16(udp->dst_port);
            u16 sport = bswap16(udp->src_port);
            u16 ulen = (u16)(l4_len - sizeof(udp_hdr_t));
            for (int i = 0; i < MAX_SOCKETS; i++) {
                if (sockets[i].used && sockets[i].type == SOCK_DGRAM && sockets[i].local_port == dport) {
                    u16 copy = ulen < sizeof(sockets[i].rx_buf) ? ulen : (u16)sizeof(sockets[i].rx_buf);
                    for (u16 k = 0; k < copy; k++) sockets[i].rx_buf[k] = l4[sizeof(udp_hdr_t) + k];
                    sockets[i].rx_len = copy;
                    sockets[i].rx_src_ip = bswap32(ip->src_ip);
                    sockets[i].rx_src_port = sport;
                    break;
                }
            }
        }
    }
}

int net_ipv4_send(net_dev_t *dev, u32 dst_ip, u8 proto, const void *payload, u16 len) {
    if (!dev || !dev->send || len > 1480) return -1;
    u8 frame[1518];
    eth_hdr_t *eth = (eth_hdr_t *)frame;
    ipv4_hdr_t *ip = (ipv4_hdr_t *)(frame + sizeof(eth_hdr_t));
    for (int i = 0; i < 6; i++) { eth->dst[i] = 0xFF; eth->src[i] = dev->mac[i]; }
    eth->ethertype = bswap16(ETH_TYPE_IPV4);

    ip->ver_ihl = 0x45;
    ip->tos = 0;
    ip->total_len = bswap16((u16)(sizeof(ipv4_hdr_t) + len));
    ip->id = 0;
    ip->frag_off = 0;
    ip->ttl = 64;
    ip->proto = proto;
    ip->checksum = 0;
    ip->src_ip = bswap32(dev->ip);
    ip->dst_ip = bswap32(dst_ip);
    ip->checksum = ip_checksum(ip, sizeof(ipv4_hdr_t));

    const u8 *src = (const u8 *)payload;
    u8 *dst = frame + sizeof(eth_hdr_t) + sizeof(ipv4_hdr_t);
    for (u16 i = 0; i < len; i++) dst[i] = src[i];
    return dev->send(dev, frame, (u16)(sizeof(eth_hdr_t) + sizeof(ipv4_hdr_t) + len));
}

int net_udp_send(net_dev_t *dev, u32 dst_ip, u16 src_port, u16 dst_port, const void *data, u16 len) {
    if (len > 1472) return -1;
    u8 buf[1480];
    udp_hdr_t *udp = (udp_hdr_t *)buf;
    udp->src_port = bswap16(src_port);
    udp->dst_port = bswap16(dst_port);
    udp->len = bswap16((u16)(sizeof(udp_hdr_t) + len));
    udp->checksum = 0;
    const u8 *s = (const u8 *)data;
    for (u16 i = 0; i < len; i++) buf[sizeof(udp_hdr_t) + i] = s[i];
    return net_ipv4_send(dev, dst_ip, IP_PROTO_UDP, buf, (u16)(sizeof(udp_hdr_t) + len));
}

int net_tcp_send(net_dev_t *dev, u32 dst_ip, u16 src_port, u16 dst_port, u8 flags, const void *data, u16 len) {
    if (len > 1460) return -1;
    u8 buf[1480];
    tcp_hdr_t *tcp = (tcp_hdr_t *)buf;
    for (u32 i = 0; i < sizeof(tcp_hdr_t); i++) buf[i] = 0;
    tcp->src_port = bswap16(src_port);
    tcp->dst_port = bswap16(dst_port);
    tcp->data_off = (5 << 4);
    tcp->flags = flags;
    tcp->window = bswap16(4096);
    const u8 *s = (const u8 *)data;
    for (u16 i = 0; i < len; i++) buf[sizeof(tcp_hdr_t) + i] = s[i];
    return net_ipv4_send(dev, dst_ip, IP_PROTO_TCP, buf, (u16)(sizeof(tcp_hdr_t) + len));
}

int qnu_socket(int domain, int type, int protocol) {
    (void)protocol;
    if (domain != AF_INET || (type != SOCK_STREAM && type != SOCK_DGRAM)) return -1;
    for (int i = 0; i < MAX_SOCKETS; i++) {
        if (!sockets[i].used) {
            sockets[i].used = true;
            sockets[i].type = type;
            sockets[i].local_ip = 0;
            sockets[i].local_port = 0;
            sockets[i].remote_ip = 0;
            sockets[i].remote_port = 0;
            sockets[i].rx_len = 0;
            return i;
        }
    }
    return -1;
}

int qnu_bind(int fd, u32 ip, u16 port) {
    if (fd < 0 || fd >= MAX_SOCKETS || !sockets[fd].used) return -1;
    sockets[fd].local_ip = ip;
    sockets[fd].local_port = port;
    return 0;
}

int qnu_connect(int fd, u32 ip, u16 port) {
    if (fd < 0 || fd >= MAX_SOCKETS || !sockets[fd].used) return -1;
    sockets[fd].remote_ip = ip;
    sockets[fd].remote_port = port;
    return 0;
}

int qnu_sendto(int fd, const void *buf, u16 len, u32 dst_ip, u16 dst_port) {
    if (fd < 0 || fd >= MAX_SOCKETS || !sockets[fd].used || net_dev_count == 0) return -1;
    net_dev_t *dev = net_devs[0];
    if (sockets[fd].type == SOCK_DGRAM) {
        return net_udp_send(dev, dst_ip, sockets[fd].local_port, dst_port, buf, len);
    }
    return net_tcp_send(dev, dst_ip, sockets[fd].local_port, dst_port, 0x18, buf, len);
}

int qnu_recvfrom(int fd, void *buf, u16 max_len, u32 *src_ip, u16 *src_port) {
    if (fd < 0 || fd >= MAX_SOCKETS || !sockets[fd].used || !buf) return -1;
    if (sockets[fd].rx_len == 0) return 0;
    u16 n = sockets[fd].rx_len < max_len ? sockets[fd].rx_len : max_len;
    u8 *dst = (u8 *)buf;
    for (u16 i = 0; i < n; i++) dst[i] = sockets[fd].rx_buf[i];
    if (src_ip) *src_ip = sockets[fd].rx_src_ip;
    if (src_port) *src_port = sockets[fd].rx_src_port;
    sockets[fd].rx_len = 0;
    return (int)n;
}

int qnu_close(int fd) {
    if (fd < 0 || fd >= MAX_SOCKETS || !sockets[fd].used) return -1;
    sockets[fd].used = false;
    return 0;
}
