// kernel/rust/src/usb.rs: USB host-controller registry and device attach (replaces kernel/drivers/usb.c).
use core::ffi::c_void;
use core::ptr::{addr_of, read_unaligned};

pub const USB_CLASS_HID: u8 = 0x03;
const MAX_USB_HC: usize = 8;
const MAX_USB_DEV: usize = 32;

#[repr(C, packed)]
pub struct UsbSetup {
    pub bm_request_type: u8,
    pub b_request: u8,
    pub w_value: u16,
    pub w_index: u16,
    pub w_length: u16,
}

#[repr(C, packed)]
pub struct UsbDevDesc {
    pub b_length: u8,
    pub b_descriptor_type: u8,
    pub bcd_usb: u16,
    pub b_device_class: u8,
    pub b_device_sub_class: u8,
    pub b_device_protocol: u8,
    pub b_max_packet_size0: u8,
    pub id_vendor: u16,
    pub id_product: u16,
    pub bcd_device: u16,
    pub i_manufacturer: u8,
    pub i_product: u8,
    pub i_serial_number: u8,
    pub b_num_configurations: u8,
}

pub type ControlXfer = unsafe extern "C" fn(*mut UsbHc, u8, *mut UsbSetup, *mut c_void, u16) -> i32;
pub type IntrXfer = unsafe extern "C" fn(*mut UsbHc, u8, u8, *mut c_void, u16) -> i32;

#[repr(C)]
pub struct UsbHc {
    pub name: [u8; 16],
    pub control_xfer: Option<ControlXfer>,
    pub intr_xfer: Option<IntrXfer>,
    pub priv_data: *mut c_void,
}

#[repr(C)]
#[derive(Copy, Clone)]
pub struct UsbDev {
    pub addr: u8,
    pub dev_class: u8,
    pub subclass: u8,
    pub protocol: u8,
    pub vendor_id: u16,
    pub product_id: u16,
    pub hc: *mut UsbHc,
}

static mut HCS: [*mut UsbHc; MAX_USB_HC] = [core::ptr::null_mut(); MAX_USB_HC];
static mut HC_COUNT: i32 = 0;
static mut DEVS: [UsbDev; MAX_USB_DEV] = [UsbDev {
    addr: 0,
    dev_class: 0,
    subclass: 0,
    protocol: 0,
    vendor_id: 0,
    product_id: 0,
    hc: core::ptr::null_mut(),
}; MAX_USB_DEV];
static mut DEV_COUNT: i32 = 0;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
    fn log_write(s: *const u8);
    fn usb_hid_attach(dev: *mut UsbDev);
    fn pci_usb_dump();
    fn xhci_init();
    fn ehci_init();
}

#[no_mangle]
pub unsafe extern "C" fn usb_register_hc(hc: *mut UsbHc) -> i32 {
    if hc.is_null() || HC_COUNT >= MAX_USB_HC as i32 {
        return -1;
    }
    HCS[HC_COUNT as usize] = hc;
    HC_COUNT += 1;
    log_printf(
        b"[USB] registered host controller %s\n\0".as_ptr(),
        (*hc).name.as_ptr(),
    );
    0
}

#[no_mangle]
pub unsafe extern "C" fn usb_attach_device(
    hc: *mut UsbHc,
    addr: u8,
    desc: *const UsbDevDesc,
) -> i32 {
    if hc.is_null() || desc.is_null() || DEV_COUNT >= MAX_USB_DEV as i32 {
        return -1;
    }
    let idx = DEV_COUNT as usize;
    let d = &mut DEVS[idx];
    DEV_COUNT += 1;
    d.addr = addr;
    d.dev_class = read_unaligned(addr_of!((*desc).b_device_class));
    d.subclass = read_unaligned(addr_of!((*desc).b_device_sub_class));
    d.protocol = read_unaligned(addr_of!((*desc).b_device_protocol));
    d.vendor_id = read_unaligned(addr_of!((*desc).id_vendor));
    d.product_id = read_unaligned(addr_of!((*desc).id_product));
    d.hc = hc;
    log_printf(
        b"[USB] attached dev addr=%u vid=0x%x pid=0x%x class=0x%x\n\0".as_ptr(),
        addr as u32,
        d.vendor_id as u32,
        d.product_id as u32,
        d.dev_class as u32,
    );
    if d.dev_class == USB_CLASS_HID || d.dev_class == 0 {
        usb_hid_attach(d as *mut UsbDev);
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn usb_init() {
    log_write(b"[USB] initializing USB stack\n\0".as_ptr());
    pci_usb_dump();
    xhci_init();
    ehci_init();
    log_printf(
        b"[OK] USB stack ready (%d host controllers, %d devices)\n\0".as_ptr(),
        HC_COUNT,
        DEV_COUNT,
    );
}
