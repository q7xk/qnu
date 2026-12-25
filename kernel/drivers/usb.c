// kernel/drivers/usb.c: defines usb_register_hc, usb_attach_device, usb_init.
#include <qnu/usb.h>
#include <qnu/log.h>
#include <qnu/pci.h>

#define MAX_USB_HC 8
#define MAX_USB_DEV 32

static usb_hc_t *hcs[MAX_USB_HC];
static int hc_count = 0;
static usb_dev_t devs[MAX_USB_DEV];
static int dev_count = 0;

int usb_register_hc(usb_hc_t *hc) {
    if (!hc || hc_count >= MAX_USB_HC) return -1;
    hcs[hc_count++] = hc;
    log_printf("[USB] registered host controller %s\n", hc->name);
    return 0;
}

int usb_attach_device(usb_hc_t *hc, u8 addr, const usb_dev_desc_t *desc) {
    if (!hc || !desc || dev_count >= MAX_USB_DEV) return -1;
    usb_dev_t *d = &devs[dev_count++];
    d->addr = addr;
    d->dev_class = desc->bDeviceClass;
    d->subclass = desc->bDeviceSubClass;
    d->protocol = desc->bDeviceProtocol;
    d->vendor_id = desc->idVendor;
    d->product_id = desc->idProduct;
    d->hc = hc;
    log_printf("[USB] attached dev addr=%u vid=0x%x pid=0x%x class=0x%x\n",
               addr, d->vendor_id, d->product_id, d->dev_class);
    if (d->dev_class == USB_CLASS_HID || d->dev_class == 0) {
        usb_hid_attach(d);
    }
    return 0;
}

void usb_init(void) {
    log_write("[USB] initializing USB stack\n");
    pci_usb_dump();
    xhci_init();
    ehci_init();
    log_printf("[OK] USB stack ready (%d host controllers, %d devices)\n", hc_count, dev_count);
}
