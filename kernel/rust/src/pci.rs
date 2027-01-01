// kernel/rust/src/pci.rs: PCI configuration space enumeration (pci_read, check_func, pci_init).
use crate::abi::{inl, outl};

#[repr(C)]
#[derive(Copy, Clone)]
struct PciDev {
    bus: u8,
    dev: u8,
    func: u8,
    cls: u8,
    sub: u8,
    vend: u16,
    dev_id: u16,
}

static mut DEVS: [PciDev; 128] = [PciDev {
    bus: 0,
    dev: 0,
    func: 0,
    cls: 0,
    sub: 0,
    vend: 0,
    dev_id: 0,
}; 128];
static mut COUNT: i32 = 0;

extern "C" {
    fn log_printf(fmt: *const u8, ...);
    fn log_write(s: *const u8);
}

unsafe fn pci_read(bus: u8, dev: u8, func: u8, off: u8) -> u32 {
    let addr = (1u32 << 31)
        | ((bus as u32) << 16)
        | ((dev as u32) << 11)
        | ((func as u32) << 8)
        | ((off as u32) & 0xFC);
    outl(0xCF8, addr);
    inl(0xCFC)
}

unsafe fn check_func(bus: u8, dev: u8, func: u8) {
    let id = pci_read(bus, dev, func, 0);
    if (id & 0xFFFF) == 0xFFFF {
        return;
    }
    let cls = pci_read(bus, dev, func, 0x08);
    let class_id = ((cls >> 24) & 0xFF) as u8;
    let subclass = ((cls >> 16) & 0xFF) as u8;
    if COUNT < 128 {
        DEVS[COUNT as usize] = PciDev {
            bus,
            dev,
            func,
            cls: class_id,
            sub: subclass,
            vend: (id & 0xFFFF) as u16,
            dev_id: ((id >> 16) & 0xFFFF) as u16,
        };
    }
    log_printf(
        b" PCI %x:%x.%u vend=%x dev=%x class=%x:%x\n\0".as_ptr(),
        bus as u32,
        dev as u32,
        func as u32,
        id & 0xFFFF,
        (id >> 16) & 0xFFFF,
        class_id as u32,
        subclass as u32,
    );
    let vend = (id & 0xFFFF) as u16;
    let dev_id = ((id >> 16) & 0xFFFF) as u16;
    let name = crate::tables::pci_device_name(vend, dev_id);
    if name.len() > 1 {
        log_printf(b"     %s\n\0".as_ptr(), name.as_ptr());
    }
    COUNT += 1;
}

#[no_mangle]
pub unsafe extern "C" fn pci_init() {
    COUNT = 0;
    let mut bus: u16 = 0;
    while bus < 256 {
        let mut dev: u8 = 0;
        while dev < 32 {
            let id = pci_read(bus as u8, dev, 0, 0);
            if (id & 0xFFFF) == 0xFFFF {
                dev += 1;
                continue;
            }
            let hdr = pci_read(bus as u8, dev, 0, 0x0C);
            let mf = ((hdr >> 16) & 0x80) != 0;
            check_func(bus as u8, dev, 0);
            if mf {
                let mut f: u8 = 1;
                while f < 8 {
                    check_func(bus as u8, dev, f);
                    f += 1;
                }
            }
            dev += 1;
        }
        bus += 1;
    }
    log_printf(b"[OK] PCI enumerated (%d devices)\n\0".as_ptr(), COUNT);
}

#[no_mangle]
pub unsafe extern "C" fn pci_dump() {
    pci_init();
}

#[no_mangle]
pub unsafe extern "C" fn pci_wireless_dump() {
    let mut found: i32 = 0;
    let mut i: i32 = 0;
    while i < COUNT && i < 128 {
        let d = DEVS[i as usize];
        if d.cls == 0x02 && d.sub == 0x80 {
            log_printf(
                b" WiFi PCI: %x:%x.%u vend=%x dev=%x\n\0".as_ptr(),
                d.bus as u32,
                d.dev as u32,
                d.func as u32,
                d.vend as u32,
                d.dev_id as u32,
            );
            found += 1;
        }
        if d.cls == 0x0D && d.sub == 0x11 {
            log_printf(
                b" Bluetooth PCI: %x:%x.%u vend=%x dev=%x\n\0".as_ptr(),
                d.bus as u32,
                d.dev as u32,
                d.func as u32,
                d.vend as u32,
                d.dev_id as u32,
            );
            found += 1;
        }
        i += 1;
    }
    if found == 0 {
        log_write(b" No WiFi/BLE PCI controllers detected. USB wireless devices unsupported (no USB stack).\n\0".as_ptr());
    }
}

#[no_mangle]
pub unsafe extern "C" fn pci_usb_dump() {
    let mut found: i32 = 0;
    let mut i: i32 = 0;
    while i < COUNT && i < 128 {
        let d = DEVS[i as usize];
        if d.cls == 0x0C && d.sub == 0x03 {
            log_printf(
                b" USB controller: %x:%x.%u vend=%x dev=%x progif? xHCI/EHCI/UHCI\n\0".as_ptr(),
                d.bus as u32,
                d.dev as u32,
                d.func as u32,
                d.vend as u32,
                d.dev_id as u32,
            );
            found += 1;
        }
        i += 1;
    }
    if found == 0 {
        log_write(b" No USB controllers detected\n\0".as_ptr());
    }
}

#[no_mangle]
pub unsafe extern "C" fn pci_storage_dump() {
    let mut found: i32 = 0;
    let mut i: i32 = 0;
    while i < COUNT && i < 128 {
        let d = DEVS[i as usize];
        if d.cls == 0x01 {
            log_printf(
                b" Storage controller: %x:%x.%u vend=%x dev=%x class=%x:%x\n\0".as_ptr(),
                d.bus as u32,
                d.dev as u32,
                d.func as u32,
                d.vend as u32,
                d.dev_id as u32,
                d.cls as u32,
                d.sub as u32,
            );
            found += 1;
        }
        i += 1;
    }
    if found == 0 {
        log_write(b" No storage controllers detected\n\0".as_ptr());
    }
}

#[no_mangle]
pub unsafe extern "C" fn pci_read32(bus: u8, dev: u8, func: u8, off: u8) -> u32 {
    pci_read(bus, dev, func, off)
}

#[no_mangle]
pub unsafe extern "C" fn pci_write32(bus: u8, dev: u8, func: u8, off: u8, val: u32) {
    let addr = (1u32 << 31)
        | ((bus as u32) << 16)
        | ((dev as u32) << 11)
        | ((func as u32) << 8)
        | ((off as u32) & 0xFC);
    outl(0xCF8, addr);
    outl(0xCFC, val);
}

#[no_mangle]
pub unsafe extern "C" fn pci_dev_count() -> i32 {
    COUNT
}

#[no_mangle]
pub unsafe extern "C" fn pci_has_ethernet() -> bool {
    let mut i = 0i32;
    while i < COUNT && i < 128 {
        let d = DEVS[i as usize];
        if d.cls == 0x02 && d.sub == 0x00 {
            return true;
        }
        i += 1;
    }
    false
}

#[no_mangle]
pub unsafe extern "C" fn pci_has_wifi() -> bool {
    let mut i = 0i32;
    while i < COUNT && i < 128 {
        let d = DEVS[i as usize];
        if d.cls == 0x02 && d.sub == 0x80 {
            return true;
        }
        i += 1;
    }
    false
}

#[no_mangle]
pub unsafe extern "C" fn pci_has_bluetooth() -> bool {
    let mut i = 0i32;
    while i < COUNT && i < 128 {
        let d = DEVS[i as usize];
        if d.cls == 0x0D && d.sub == 0x11 {
            return true;
        }
        i += 1;
    }
    false
}
