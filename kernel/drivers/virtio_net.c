// kernel/drivers/virtio_net.c: defines virtio_net_send, virtio_net_poll, virtio_net_init.
#include <qnu/net.h>
#include <qnu/pci.h>
#include <qnu/mm.h>
#include <qnu/boot.h>
#include <qnu/io.h>
#include <qnu/log.h>

#define VIRTIO_VENDOR  0x1AF4
#define VIRTIO_NET_DEV 0x1000
#define VRING_ALIGN    4096
#define PAGE           4096

#define VIRTIO_PCI_HOST_FEATURES  0x00
#define VIRTIO_PCI_GUEST_FEATURES 0x04
#define VIRTIO_PCI_QUEUE_PFN      0x08
#define VIRTIO_PCI_QUEUE_NUM      0x0C
#define VIRTIO_PCI_QUEUE_SEL      0x0E
#define VIRTIO_PCI_QUEUE_NOTIFY   0x10
#define VIRTIO_PCI_STATUS         0x12

#define VIRTIO_STATUS_ACK       1
#define VIRTIO_STATUS_DRIVER    2
#define VIRTIO_STATUS_DRIVER_OK 4

#define VRING_DESC_F_NEXT  1
#define VRING_DESC_F_WRITE 2

typedef struct { u64 addr; u32 len; u16 flags; u16 next; } __attribute__((packed)) vnet_desc_t;
typedef struct { u16 flags; u16 idx; u16 ring[]; } __attribute__((packed)) vnet_avail_t;
typedef struct { u32 id; u32 len; } __attribute__((packed)) vnet_used_elem_t;
typedef struct { u16 flags; u16 idx; vnet_used_elem_t ring[]; } __attribute__((packed)) vnet_used_t;

typedef struct {
    u8 flags;
    u8 gso_type;
    u16 hdr_len;
    u16 gso_size;
    u16 csum_start;
    u16 csum_offset;
} __attribute__((packed)) virtio_net_hdr_t;

static net_dev_t vnet_dev;
static u16 iobase = 0;
static u64 hhdm = 0;
static vnet_desc_t *tx_desc = 0;
static vnet_avail_t *tx_avail = 0;
static vnet_used_t *tx_used = 0;
static u16 tx_num = 0;

static int virtio_net_send(net_dev_t *dev, const void *frame, u16 len) {
    (void)dev;
    if (!iobase || !tx_desc || !frame || len > 1514) return -1;
    u8 *pkt = (u8 *)pmm_alloc_page();
    if (!pkt) return -1;
    for (u32 i = 0; i < sizeof(virtio_net_hdr_t); i++) pkt[i] = 0;
    const u8 *src = (const u8 *)frame;
    for (u16 i = 0; i < len; i++) pkt[sizeof(virtio_net_hdr_t) + i] = src[i];

    u64 phys = (u64)pkt - hhdm;
    tx_desc[0].addr = phys;
    tx_desc[0].len = sizeof(virtio_net_hdr_t) + len;
    tx_desc[0].flags = 0;
    tx_desc[0].next = 0;

    u16 idx = tx_avail->idx;
    tx_avail->ring[idx % tx_num] = 0;
    __asm__ volatile("" ::: "memory");
    tx_avail->idx = idx + 1;
    __asm__ volatile("" ::: "memory");
    outw(iobase + VIRTIO_PCI_QUEUE_NOTIFY, 1);

    pmm_free_page(pkt);
    return 0;
}

static void virtio_net_poll(net_dev_t *dev) {
    (void)dev;
    (void)tx_used;
}

void virtio_net_init(void) {
    int found = 0;
    u8 bus = 0, dev = 0;
    for (u16 b = 0; b < 256 && !found; b++) {
        for (u8 d = 0; d < 32 && !found; d++) {
            u32 id = pci_read32((u8)b, d, 0, 0);
            if ((id & 0xFFFF) == VIRTIO_VENDOR && ((id >> 16) & 0xFFFF) == VIRTIO_NET_DEV) {
                bus = (u8)b;
                dev = d;
                found = 1;
            }
        }
    }
    if (!found) {
        log_write("[virtio-net] no virtio-net-pci device\n");
        return;
    }
    u32 bar0 = pci_read32(bus, dev, 0, 0x10);
    if (!(bar0 & 1)) {
        log_write("[virtio-net] BAR0 not IO space\n");
        return;
    }
    iobase = (u16)(bar0 & ~3u);
    hhdm = boot_info_get()->hhdm_offset;

    outb(iobase + VIRTIO_PCI_STATUS, 0);
    outb(iobase + VIRTIO_PCI_STATUS, VIRTIO_STATUS_ACK);
    outb(iobase + VIRTIO_PCI_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER);
    (void)inl(iobase + VIRTIO_PCI_HOST_FEATURES);
    outl(iobase + VIRTIO_PCI_GUEST_FEATURES, 0);

    outw(iobase + VIRTIO_PCI_QUEUE_SEL, 1); /* TX queue */
    tx_num = inw(iobase + VIRTIO_PCI_QUEUE_NUM);
    if (tx_num == 0) tx_num = 8;
    u8 *q = (u8 *)pmm_alloc_pages(2);
    if (!q) return;
    u64 qphys = (u64)q - hhdm;
    tx_desc = (vnet_desc_t *)q;
    tx_avail = (vnet_avail_t *)(q + sizeof(vnet_desc_t) * tx_num);
    tx_used = (vnet_used_t *)(q + VRING_ALIGN);
    outl(iobase + VIRTIO_PCI_QUEUE_PFN, (u32)(qphys / PAGE));
    outb(iobase + VIRTIO_PCI_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_DRIVER_OK);

    vnet_dev.name[0]='e'; vnet_dev.name[1]='t'; vnet_dev.name[2]='h'; vnet_dev.name[3]='0'; vnet_dev.name[4]=0;
    for (int i = 0; i < 6; i++) vnet_dev.mac[i] = inb(iobase + 0x14 + (u16)i);
    vnet_dev.ip = 0x0A00020F;      /* 10.0.2.15 */
    vnet_dev.netmask = 0xFFFFFF00; /* 255.255.255.0 */
    vnet_dev.gateway = 0x0A000202; /* 10.0.2.2 */
    vnet_dev.send = virtio_net_send;
    vnet_dev.poll = virtio_net_poll;
    vnet_dev.priv = 0;
    net_register_dev(&vnet_dev);
    log_printf("[OK] virtio-net initialized (%s mac=%x:%x:%x:%x:%x:%x)\n",
               vnet_dev.name, vnet_dev.mac[0], vnet_dev.mac[1], vnet_dev.mac[2],
               vnet_dev.mac[3], vnet_dev.mac[4], vnet_dev.mac[5]);
}
