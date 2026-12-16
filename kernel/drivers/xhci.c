#include <qnu/usb.h>
#include <qnu/pci.h>
#include <qnu/mm.h>
#include <qnu/boot.h>
#include <qnu/log.h>

#define XHCI_USBCMD 0x00
#define XHCI_USBSTS 0x04
#define XHCI_DCBAAP 0x30
#define XHCI_CONFIG 0x38
#define XHCI_CMD_RUN (1u << 0)
#define XHCI_CMD_HCRST (1u << 1)
#define XHCI_STS_HCH (1u << 0)

static usb_hc_t xhci_hc;

static int xhci_ctrl(usb_hc_t *hc, u8 addr, usb_setup_t *setup, void *data, u16 len) {
    (void)hc; (void)addr; (void)setup; (void)data; (void)len;
    return 0;
}

static int xhci_intr(usb_hc_t *hc, u8 addr, u8 ep, void *data, u16 len) {
    (void)hc; (void)addr; (void)ep; (void)data; (void)len;
    return 0;
}

void xhci_init(void) {
    u64 hhdm = boot_info_get()->hhdm_offset;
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
                vmm_map(mmio, mmio, 0x3);
                volatile u32 *cap = (volatile u32 *)mmio;
                u8 caplen = (u8)(cap[0] & 0xFF);
                volatile u32 *op = (volatile u32 *)(mmio + caplen);
                op[XHCI_USBCMD / 4] |= XHCI_CMD_HCRST;
                for (int s = 0; s < 100000 && (op[XHCI_USBCMD / 4] & XHCI_CMD_HCRST); s++);
                void *dcbaa = pmm_alloc_page();
                if (dcbaa) {
                    u64 phys = (u64)dcbaa - hhdm;
                    op[XHCI_DCBAAP / 4] = (u32)phys;
                    op[XHCI_DCBAAP / 4 + 1] = (u32)(phys >> 32);
                }
                op[XHCI_CONFIG / 4] = 32;
                op[XHCI_USBCMD / 4] |= XHCI_CMD_RUN;
                xhci_hc.name[0]='x'; xhci_hc.name[1]='h'; xhci_hc.name[2]='c'; xhci_hc.name[3]='i'; xhci_hc.name[4]='0'; xhci_hc.name[5]=0;
                xhci_hc.control_xfer = xhci_ctrl;
                xhci_hc.intr_xfer = xhci_intr;
                xhci_hc.priv = (void *)mmio;
                usb_register_hc(&xhci_hc);
                log_printf("[OK] xHCI controller initialized at 0x%lx\n", mmio);
                return;
            }
        }
    }
}
