// kernel/rust/src/usb_hid.rs: USB HID keyboard/mouse polling (replaces kernel/drivers/usb_hid.c).
use crate::usb::UsbDev;
use core::ptr::null_mut;

#[repr(C, packed)]
struct HidKbdReport {
    modifiers: u8,
    reserved: u8,
    keys: [u8; 6],
}

#[allow(dead_code)]
#[repr(C, packed)]
struct HidMouseReport {
    buttons: u8,
    dx: i8,
    dy: i8,
}

static mut HID_DEVS: [*mut UsbDev; 8] = [null_mut(); 8];
static mut HID_COUNT: i32 = 0;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
}

#[no_mangle]
pub unsafe extern "C" fn usb_hid_attach(dev: *mut UsbDev) {
    if dev.is_null() || HID_COUNT >= 8 {
        return;
    }
    HID_DEVS[HID_COUNT as usize] = dev;
    HID_COUNT += 1;
    log_printf(
        b"[USB-HID] attached HID device addr=%u\n\0".as_ptr(),
        (*dev).addr as u32,
    );
}

#[no_mangle]
pub unsafe extern "C" fn usb_hid_poll() {
    let mut i = 0;
    while i < HID_COUNT {
        let d = HID_DEVS[i as usize];
        if !d.is_null() && !(*d).hc.is_null() {
            if let Some(intr_xfer) = (*(*d).hc).intr_xfer {
                let mut rep = HidKbdReport {
                    modifiers: 0,
                    reserved: 0,
                    keys: [0; 6],
                };
                let _ = intr_xfer((*d).hc, (*d).addr, 1, &mut rep as *mut _ as *mut core::ffi::c_void, 8);
            }
        }
        i += 1;
    }
}
