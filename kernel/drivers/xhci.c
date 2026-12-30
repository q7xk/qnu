// kernel/drivers/xhci.c: defines xhci_ring_cmd_doorbell, xhci_submit_cmd, xhci_poll_event.
#include <qnu/usb.h>
#include <qnu/pci.h>
#include <qnu/mm.h>
#include <qnu/boot.h>
#include <qnu/log.h>

#define XHCI_USBCMD 0x00
#define XHCI_USBSTS 0x04
#define XHCI_CRCR   0x18
#define XHCI_DCBAAP 0x30
#define XHCI_CONFIG 0x38
#define XHCI_CMD_RUN   (1u << 0)
#define XHCI_CMD_HCRST (1u << 1)

#define TRB_TYPE_NOOP_CMD 23
#define TRB_TYPE_LINK     6
#define TRB_CYCLE         (1u << 0)
#define TRB_LINK_TC       (1u << 1)

#define XHCI_RING_SIZE 64

typedef struct {
    u64 param;
    u32 status;
    u32 control;
} __attribute__((packed)) xhci_trb_t;

typedef struct {
    u64 ring_base;
    u32 ring_size;
    u32 rsv;
} __attribute__((packed)) xhci_erst_t;

static usb_hc_t xhci_hc;
static xhci_trb_t *cmd_ring = 0;
static xhci_trb_t *evt_ring = 0;
static u32 cmd_enq = 0;
static u8 cmd_cycle = 1;
static u32 evt_deq = 0;
static u8 evt_cycle = 1;
static volatile u32 *xhci_op = 0;
static volatile u32 *xhci_db = 0;
static volatile u32 *xhci_rt = 0;
static u64 xhci_hhdm = 0;

static void xhci_ring_cmd_doorbell(void) {
    if (xhci_db) {
        __asm__ volatile("" ::: "memory");
        xhci_db[0] = 0; /* Slot 0, Target 0 = Command Ring */
    }
}

static int xhci_submit_cmd(u64 param, u32 status, u32 type) {
    if (!cmd_ring) return -1;
    xhci_trb_t *trb = &cmd_ring[cmd_enq];
    trb->param = param;
    trb->status = status;
    trb->control = (type << 10) | (cmd_cycle ? TRB_CYCLE : 0);
    cmd_enq++;
    if (cmd_enq >= XHCI_RING_SIZE - 1) {
        xhci_trb_t *link = &cmd_ring[XHCI_RING_SIZE - 1];
        link->param = (u64)cmd_ring - xhci_hhdm;
        link->status = 0;
        link->control = (TRB_TYPE_LINK << 10) | TRB_LINK_TC | (cmd_cycle ? TRB_CYCLE : 0);
        cmd_enq = 0;
        cmd_cycle ^= 1;
    }
    xhci_ring_cmd_doorbell();
    return 0;
}

static int xhci_poll_event(xhci_trb_t *out) {
    if (!evt_ring) return 0;
    xhci_trb_t *trb = &evt_ring[evt_deq];
    if ((trb->control & TRB_CYCLE) != evt_cycle) return 0;
    if (out) *out = *trb;
    evt_deq++;
    if (evt_deq >= XHCI_RING_SIZE) {
        evt_deq = 0;
        evt_cycle ^= 1;
    }
    if (xhci_rt) {
        u64 erdp = ((u64)&evt_ring[evt_deq] - xhci_hhdm) | (1ULL << 3);
        xhci_rt[0x20 / 4 + 6] = (u32)erdp;
        xhci_rt[0x20 / 4 + 7] = (u32)(erdp >> 32);
    }
    return 1;
}

static int xhci_ctrl(usb_hc_t *hc, u8 addr, usb_setup_t *setup, void *data, u16 len) {
    (void)hc; (void)addr; (void)setup; (void)data; (void)len;
    return xhci_submit_cmd(0, 0, TRB_TYPE_NOOP_CMD);
}

static int xhci_intr(usb_hc_t *hc, u8 addr, u8 ep, void *data, u16 len) {
    (void)hc; (void)addr; (void)ep; (void)data; (void)len;
    xhci_trb_t ev;
    return xhci_poll_event(&ev);
}

void xhci_init(void) {
    xhci_hhdm = boot_info_get()->hhdm_offset;
    for (u16 b = 0; b < 256; b++) {
        for (u8 d = 0; d < 32; d++) {
            for (u8 f = 0; f < 8; f++) {
                u32 id = pci_read32((u8)b, d, f, 0);
                if ((id & 0xFFFF) == 0xFFFF) continue;
                u32 cls = pci_read32((u8)b, d, f, 0x08);
                if (((cls >> 24) & 0xFF) != 0x0C || ((cls >> 16) & 0xFF) != 0x03 || ((cls >> 8) & 0xFF) != 0x30)
                    continue;
                u32 bar0 = pci_read32((u8)b, d, f, 0x10);
                if (bar0 & 1) continue;
                u64 mmio = bar0 & ~0xFULL;
                if (((bar0 >> 1) & 0x3) == 0x2) {
                    u32 bar1 = pci_read32((u8)b, d, f, 0x14);
                    mmio |= ((u64)bar1 << 32);
                }
                for (u64 off = 0; off < 0x10000; off += 0x1000) {
                    vmm_map(mmio + off, mmio + off, 0x3);
                }
                volatile u32 *cap = (volatile u32 *)mmio;
                u8 caplen = (u8)(cap[0] & 0xFF);
                u32 dboff = cap[0x14 / 4] & ~0x3u;
                u32 rtsoff = cap[0x18 / 4] & ~0x1Fu;
                vmm_map((mmio + caplen) & ~0xFFFULL, (mmio + caplen) & ~0xFFFULL, 0x3);
                vmm_map((mmio + dboff) & ~0xFFFULL, (mmio + dboff) & ~0xFFFULL, 0x3);
                vmm_map((mmio + rtsoff) & ~0xFFFULL, (mmio + rtsoff) & ~0xFFFULL, 0x3);
                xhci_op = (volatile u32 *)(mmio + caplen);
                xhci_db = (volatile u32 *)(mmio + dboff);
                xhci_rt = (volatile u32 *)(mmio + rtsoff);

                xhci_op[XHCI_USBCMD / 4] |= XHCI_CMD_HCRST;
                for (int s = 0; s < 100000 && (xhci_op[XHCI_USBCMD / 4] & XHCI_CMD_HCRST); s++);

                void *dcbaa = pmm_alloc_page();
                cmd_ring = (xhci_trb_t *)pmm_alloc_page();
                evt_ring = (xhci_trb_t *)pmm_alloc_page();
                xhci_erst_t *erst = (xhci_erst_t *)pmm_alloc_page();
                if (!dcbaa || !cmd_ring || !evt_ring || !erst) return;

                for (u32 i = 0; i < 4096; i++) {
                    ((u8 *)dcbaa)[i] = 0;
                    ((u8 *)cmd_ring)[i] = 0;
                    ((u8 *)evt_ring)[i] = 0;
                    ((u8 *)erst)[i] = 0;
                }

                u64 dcbaa_phys = (u64)dcbaa - xhci_hhdm;
                u64 cmd_phys = (u64)cmd_ring - xhci_hhdm;
                u64 evt_phys = (u64)evt_ring - xhci_hhdm;
                u64 erst_phys = (u64)erst - xhci_hhdm;

                xhci_op[XHCI_DCBAAP / 4] = (u32)dcbaa_phys;
                xhci_op[XHCI_DCBAAP / 4 + 1] = (u32)(dcbaa_phys >> 32);
                xhci_op[XHCI_CRCR / 4] = (u32)(cmd_phys | 1);
                xhci_op[XHCI_CRCR / 4 + 1] = (u32)(cmd_phys >> 32);

                erst[0].ring_base = evt_phys;
                erst[0].ring_size = XHCI_RING_SIZE;
                xhci_rt[0x20 / 4 + 2] = 1; /* ERSTSZ = 1 */
                xhci_rt[0x20 / 4 + 4] = (u32)erst_phys;
                xhci_rt[0x20 / 4 + 5] = (u32)(erst_phys >> 32);
                xhci_rt[0x20 / 4 + 6] = (u32)evt_phys;
                xhci_rt[0x20 / 4 + 7] = (u32)(evt_phys >> 32);

                xhci_op[XHCI_CONFIG / 4] = 32;
                xhci_op[XHCI_USBCMD / 4] |= XHCI_CMD_RUN;
                xhci_hc.name[0]='x'; xhci_hc.name[1]='h'; xhci_hc.name[2]='c'; xhci_hc.name[3]='i'; xhci_hc.name[4]='0'; xhci_hc.name[5]=0;
                xhci_hc.control_xfer = xhci_ctrl;
                xhci_hc.intr_xfer = xhci_intr;
                xhci_hc.priv = (void *)mmio;
                usb_register_hc(&xhci_hc);
                log_printf("[OK] xHCI controller initialized with Command/Event rings at 0x%lx\n", mmio);
                return;
            }
        }
    }
}
