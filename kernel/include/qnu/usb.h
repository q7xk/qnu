// kernel/include/qnu/usb.h: defines usb_init, usb_register_hc, usb_attach_device.
#ifndef QNU_USB_H
#define QNU_USB_H

#include <qnu/types.h>

#define USB_CLASS_HID 0x03

typedef struct {
    u8 bmRequestType;
    u8 bRequest;
    u16 wValue;
    u16 wIndex;
    u16 wLength;
} __attribute__((packed)) usb_setup_t;

typedef struct {
    u8 bLength;
    u8 bDescriptorType;
    u16 bcdUSB;
    u8 bDeviceClass;
    u8 bDeviceSubClass;
    u8 bDeviceProtocol;
    u8 bMaxPacketSize0;
    u16 idVendor;
    u16 idProduct;
    u16 bcdDevice;
    u8 iManufacturer;
    u8 iProduct;
    u8 iSerialNumber;
    u8 bNumConfigurations;
} __attribute__((packed)) usb_dev_desc_t;

typedef struct usb_hc {
    char name[16];
    int (*control_xfer)(struct usb_hc *hc, u8 addr, usb_setup_t *setup, void *data, u16 len);
    int (*intr_xfer)(struct usb_hc *hc, u8 addr, u8 ep, void *data, u16 len);
    void *priv;
} usb_hc_t;

typedef struct {
    u8 addr;
    u8 dev_class;
    u8 subclass;
    u8 protocol;
    u16 vendor_id;
    u16 product_id;
    usb_hc_t *hc;
} usb_dev_t;

void usb_init(void);
int usb_register_hc(usb_hc_t *hc);
int usb_attach_device(usb_hc_t *hc, u8 addr, const usb_dev_desc_t *desc);
void usb_hid_attach(usb_dev_t *dev);
void usb_hid_poll(void);
void xhci_init(void);
void ehci_init(void);

#endif
