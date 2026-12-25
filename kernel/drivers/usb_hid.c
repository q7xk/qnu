// kernel/drivers/usb_hid.c: defines usb_hid_attach, usb_hid_poll.
#include <qnu/usb.h>
#include <qnu/log.h>

typedef struct {
    u8 modifiers;
    u8 reserved;
    u8 keys[6];
} __attribute__((packed)) hid_kbd_report_t;

typedef struct {
    u8 buttons;
    i8 dx;
    i8 dy;
} __attribute__((packed)) hid_mouse_report_t;

static usb_dev_t *hid_devs[8];
static int hid_count = 0;

void usb_hid_attach(usb_dev_t *dev) {
    if (!dev || hid_count >= 8) return;
    hid_devs[hid_count++] = dev;
    log_printf("[USB-HID] attached HID device addr=%u\n", dev->addr);
}

void usb_hid_poll(void) {
    for (int i = 0; i < hid_count; i++) {
        usb_dev_t *d = hid_devs[i];
        if (!d || !d->hc || !d->hc->intr_xfer) continue;
        hid_kbd_report_t rep;
        d->hc->intr_xfer(d->hc, d->addr, 1, &rep, sizeof(rep));
    }
}
