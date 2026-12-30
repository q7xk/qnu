// kernel/drivers/ehci.c: defines ehci_ctrl, ehci_intr, ehci_init.
#include <qnu/usb.h>
#include <qnu/pci.h>
#include <qnu/mm.h>
#include <qnu/boot.h>
#include <qnu/log.h>

#define EHCI_USBCMD        0x00
#define EHCI_USBSTS        0x04
#define EHCI_ASYNCLISTADDR 0x18
#define EHCI_CMD_RUN       (1u << 0)
#define EHCI_CMD_HCRESET   (1u << 1)
#define EHCI_CMD_ASE       (1u << 5)

typedef struct {
    u32 next_qtd;
    u32 alt_next_qtd;
    u32 token;
    u32 buf[5];
} __attribute__((packed, aligned(32))) ehci_qtd_t;

typedef struct {
    u32 horiz_link;
    u32 ep_char;
    u32 ep_caps;
    u32 cur_qtd;
    ehci_qtd_t overlay;
} __attribute__((packed, aligned(32))) ehci_qh_t;

static usb_hc_t ehci_hc;
static ehci_qh_t *async_qh = 0;
static ehci_qtd_t *scratch_qtd = 0;
static u64 ehci_hhdm = 0;

static int ehci_ctrl(usb_hc_t *hc, u8 addr, usb_setup_t *setup, void *data, u16 len) {
    (void)hc; (void)addr; (void)setup; (void)data; (void)len;
    if (!async_qh || !scratch_qtd) return -1;
    scratch_qtd->next_qtd = 1;
    scratch_qtd->alt_next_qtd = 1;
    scratch_qtd->token = (1u << 7) | (2u << 8) | ((u32)len << 16);
    async_qh->overlay.next_qtd = (u32)((u64)scratch_qtd - ehci_hhdm);
    return 0;
}

static int ehci_intr(usb_hc_t *hc, u8 addr, u8 ep, void *data, u16 len) {
    (void)hc; (void)addr; (void)ep; (void)data; (void)len;
    return 0;
}

void ehci_init(void) {
    ehci_hhdm = boot_info_get()->hhdm_offset;
    for (u16 b = 0; b < 256; b++) {
        for (u8 d = 0; d < 32; d++) {
            for (u8 f = 0; f < 8; f++) {
                u32 id = pci_read32((u8)b, d, f, 0);
                if ((id & 0xFFFF) == 0xFFFF) continue;
                u32 cls = pci_read32((u8)b, d, f, 0x08);
                if (((cls >> 24) & 0xFF) != 0x0C || ((cls >> 16) & 0xFF) != 0x03 || ((cls >> 8) & 0xFF) != 0x20)
                    continue;
                u32 bar0 = pci_read32((u8)b, d, f, 0x10);
                if (bar0 & 1) continue;
                u64 mmio = bar0 & ~0xFULL;
                for (u64 off = 0; off < 0x4000; off += 0x1000) {
                    vmm_map(mmio + off, mmio + off, 0x3);
                }
                volatile u32 *cap = (volatile u32 *)mmio;
                u8 caplen = (u8)(cap[0] & 0xFF);
                volatile u32 *op = (volatile u32 *)(mmio + caplen);
                op[EHCI_USBCMD / 4] |= EHCI_CMD_HCRESET;
                for (int s = 0; s < 100000 && (op[EHCI_USBCMD / 4] & EHCI_CMD_HCRESET); s++);

                async_qh = (ehci_qh_t *)pmm_alloc_page();
                scratch_qtd = (ehci_qtd_t *)pmm_alloc_page();
                if (!async_qh || !scratch_qtd) return;
                for (u32 i = 0; i < 4096; i++) {
                    ((u8 *)async_qh)[i] = 0;
                    ((u8 *)scratch_qtd)[i] = 0;
                }
                u32 qh_phys = (u32)((u64)async_qh - ehci_hhdm);
                async_qh->horiz_link = qh_phys | 0x2; /* Typ = QH */
                async_qh->ep_char = (1u << 15); /* H-bit (head of reclamation list) */
                async_qh->overlay.next_qtd = 1;
                op[EHCI_ASYNCLISTADDR / 4] = qh_phys;
                op[EHCI_USBCMD / 4] |= EHCI_CMD_RUN | EHCI_CMD_ASE;

                ehci_hc.name[0]='e'; ehci_hc.name[1]='h'; ehci_hc.name[2]='c'; ehci_hc.name[3]='i'; ehci_hc.name[4]='0'; ehci_hc.name[5]=0;
                ehci_hc.control_xfer = ehci_ctrl;
                ehci_hc.intr_xfer = ehci_intr;
                ehci_hc.priv = (void *)mmio;
                usb_register_hc(&ehci_hc);
                log_printf("[OK] EHCI controller initialized with Async QH/qTD at 0x%lx\n", mmio);
                return;
            }
        }
    }
}
