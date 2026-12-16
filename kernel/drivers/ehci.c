#include <qnu/usb.h>
#include <qnu/pci.h>
#include <qnu/mm.h>
#include <qnu/log.h>

#define EHCI_USBCMD 0x00
#define EHCI_USBSTS 0x04
#define EHCI_CMD_RUN (1u << 0)
#define EHCI_CMD_HCRESET (1u << 1)

static usb_hc_t ehci_hc;

static int ehci_ctrl(usb_hc_t *hc, u8 addr, usb_setup_t *setup, void *data, u16 len) {
    (void)hc; (void)addr; (void)setup; (void)data; (void)len;
    return 0;
}

static int ehci_intr(usb_hc_t *hc, u8 addr, u8 ep, void *data, u16 len) {
    (void)hc; (void)addr; (void)ep; (void)data; (void)len;
    return 0;
}

void ehci_init(void) {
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
                vmm_map(mmio, mmio, 0x3);
                volatile u32 *cap = (volatile u32 *)mmio;
                u8 caplen = (u8)(cap[0] & 0xFF);
                volatile u32 *op = (volatile u32 *)(mmio + caplen);
                op[EHCI_USBCMD / 4] |= EHCI_CMD_HCRESET;
                for (int s = 0; s < 100000 && (op[EHCI_USBCMD / 4] & EHCI_CMD_HCRESET); s++);
                op[EHCI_USBCMD / 4] |= EHCI_CMD_RUN;
                ehci_hc.name[0]='e'; ehci_hc.name[1]='h'; ehci_hc.name[2]='c'; ehci_hc.name[3]='i'; ehci_hc.name[4]='0'; ehci_hc.name[5]=0;
                ehci_hc.control_xfer = ehci_ctrl;
                ehci_hc.intr_xfer = ehci_intr;
                ehci_hc.priv = (void *)mmio;
                usb_register_hc(&ehci_hc);
                log_printf("[OK] EHCI controller initialized at 0x%lx\n", mmio);
                return;
            }
        }
    }
}
