// kernel/include/qnu/net.h: defines net_register_dev, net_rx_frame, net_ipv4_send.
#ifndef QNU_NET_H
#define QNU_NET_H

#include <qnu/types.h>

#define ETH_TYPE_ARP  0x0806
#define ETH_TYPE_IPV4 0x0800

#define IP_PROTO_ICMP 1
#define IP_PROTO_TCP  6
#define IP_PROTO_UDP  17

#define AF_INET     2
#define SOCK_STREAM 1
#define SOCK_DGRAM  2

typedef struct {
    u8 dst[6];
    u8 src[6];
    u16 ethertype;
} __attribute__((packed)) eth_hdr_t;

typedef struct {
    u16 htype;
    u16 ptype;
    u8 hlen;
    u8 plen;
    u16 oper;
    u8 sha[6];
    u32 spa;
    u8 tha[6];
    u32 tpa;
} __attribute__((packed)) arp_pkt_t;

typedef struct {
    u8 ver_ihl;
    u8 tos;
    u16 total_len;
    u16 id;
    u16 frag_off;
    u8 ttl;
    u8 proto;
    u16 checksum;
    u32 src_ip;
    u32 dst_ip;
} __attribute__((packed)) ipv4_hdr_t;

typedef struct {
    u8 type;
    u8 code;
    u16 checksum;
    u16 id;
    u16 seq;
} __attribute__((packed)) icmp_hdr_t;

typedef struct {
    u16 src_port;
    u16 dst_port;
    u16 len;
    u16 checksum;
} __attribute__((packed)) udp_hdr_t;

typedef struct {
    u16 src_port;
    u16 dst_port;
    u32 seq;
    u32 ack;
    u8 data_off;
    u8 flags;
    u16 window;
    u16 checksum;
    u16 urgent;
} __attribute__((packed)) tcp_hdr_t;

typedef struct net_dev {
    char name[16];
    u8 mac[6];
    u32 ip;
    u32 netmask;
    u32 gateway;
    int (*send)(struct net_dev *dev, const void *frame, u16 len);
    void (*poll)(struct net_dev *dev);
    void *priv;
} net_dev_t;

int net_register_dev(net_dev_t *dev);
void net_rx_frame(net_dev_t *dev, const void *frame, u16 len);
int net_ipv4_send(net_dev_t *dev, u32 dst_ip, u8 proto, const void *payload, u16 len);
int net_udp_send(net_dev_t *dev, u32 dst_ip, u16 src_port, u16 dst_port, const void *data, u16 len);
int net_tcp_send(net_dev_t *dev, u32 dst_ip, u16 src_port, u16 dst_port, u8 flags, const void *data, u16 len);

int qnu_socket(int domain, int type, int protocol);
int qnu_bind(int fd, u32 ip, u16 port);
int qnu_connect(int fd, u32 ip, u16 port);
int qnu_sendto(int fd, const void *buf, u16 len, u32 dst_ip, u16 dst_port);
int qnu_recvfrom(int fd, void *buf, u16 max_len, u32 *src_ip, u16 *src_port);
int qnu_close(int fd);

void virtio_net_init(void);

#endif
