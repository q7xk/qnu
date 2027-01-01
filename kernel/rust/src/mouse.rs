//! PS/2 mouse driver (IRQ12) supporting pixel-resolution GUI cursor and button state.
use crate::abi::{inb, outb};

static mut CYCLE: u8 = 0;
static mut PKT: [u8; 3] = [0u8; 3];
static mut MOUSE_X: i32 = 512;
static mut MOUSE_Y: i32 = 384;
static mut MOUSE_BUTTONS: u8 = 0;
static mut MAX_X: i32 = 1023;
static mut MAX_Y: i32 = 767;
static mut MOVED: bool = false;

unsafe fn ps2_wait_write() {
    let mut i: u32 = 0;
    while i < 100000 {
        if (inb(0x64) & 0x02) == 0 {
            return;
        }
        i += 1;
    }
}

unsafe fn ps2_wait_read() -> bool {
    let mut i: u32 = 0;
    while i < 100000 {
        if (inb(0x64) & 0x01) != 0 {
            return true;
        }
        i += 1;
    }
    false
}

unsafe fn mouse_write(val: u8) {
    ps2_wait_write();
    outb(0x64, 0xD4);
    ps2_wait_write();
    outb(0x60, val);
}

#[no_mangle]
pub unsafe extern "C" fn mouse_set_bounds(max_x: i32, max_y: i32) {
    if max_x > 0 {
        MAX_X = max_x;
    }
    if max_y > 0 {
        MAX_Y = max_y;
    }
    if MOUSE_X > MAX_X {
        MOUSE_X = MAX_X / 2;
    }
    if MOUSE_Y > MAX_Y {
        MOUSE_Y = MAX_Y / 2;
    }
}

#[no_mangle]
pub unsafe extern "C" fn mouse_set_pos(x: i32, y: i32) {
    MOUSE_X = if x < 0 { 0 } else if x > MAX_X { MAX_X } else { x };
    MOUSE_Y = if y < 0 { 0 } else if y > MAX_Y { MAX_Y } else { y };
    MOVED = true;
}

#[no_mangle]
pub unsafe extern "C" fn mouse_init() {
    CYCLE = 0;
    MOUSE_X = MAX_X / 2;
    MOUSE_Y = MAX_Y / 2;
    MOUSE_BUTTONS = 0;
    MOVED = false;

    // Enable auxiliary PS/2 device (mouse).
    ps2_wait_write();
    outb(0x64, 0xA8);

    // Enable IRQ12 in controller command byte while preserving IRQ1 (keyboard).
    ps2_wait_write();
    outb(0x64, 0x20);
    if ps2_wait_read() {
        let mut status = inb(0x60);
        status |= 0x02; // enable aux IRQ12
        status |= 0x01; // keep kbd IRQ1 enabled
        status &= !0x20; // clear aux clock disable
        ps2_wait_write();
        outb(0x64, 0x60);
        ps2_wait_write();
        outb(0x60, status);
    }

    // Use defaults and enable packet streaming.
    mouse_write(0xF6);
    if ps2_wait_read() {
        let _ = inb(0x60);
    }
    // Set sample rate to 100 Hz for smoother cursor motion.
    mouse_write(0xF3);
    if ps2_wait_read() {
        let _ = inb(0x60);
    }
    mouse_write(100);
    if ps2_wait_read() {
        let _ = inb(0x60);
    }
    mouse_write(0xF4);
    if ps2_wait_read() {
        let _ = inb(0x60);
    }
}

#[no_mangle]
pub unsafe extern "C" fn mouse_handle_byte(b: u8) {
    // Byte 0 of a standard PS/2 mouse packet always has bit 3 set.
    if CYCLE == 0 && (b & 0x08) == 0 {
        return;
    }
    PKT[CYCLE as usize] = b;
    CYCLE += 1;
    if CYCLE < 3 {
        return;
    }
    CYCLE = 0;
    let flags = PKT[0];
    // Ignore overflow packets that can spike cursor position.
    if (flags & 0xC0) != 0 {
        return;
    }
    let dx = PKT[1] as i8 as i32;
    let dy = PKT[2] as i8 as i32;
    MOUSE_BUTTONS = flags & 0x07;

    let mut nx = MOUSE_X + dx;
    let mut ny = MOUSE_Y - dy;
    if nx < 0 {
        nx = 0;
    } else if nx > MAX_X {
        nx = MAX_X;
    }
    if ny < 0 {
        ny = 0;
    } else if ny > MAX_Y {
        ny = MAX_Y;
    }
    if nx != MOUSE_X || ny != MOUSE_Y {
        MOVED = true;
    }
    MOUSE_X = nx;
    MOUSE_Y = ny;
}

#[no_mangle]
pub unsafe extern "C" fn mouse_irq() {
    let mut guard: u32 = 0;
    while guard < 64 {
        let status = inb(0x64);
        if (status & 0x01) == 0 {
            break;
        }
        let data = inb(0x60);
        if (status & 0x20) != 0 {
            mouse_handle_byte(data);
        }
        guard += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn mouse_get_x() -> i32 {
    MOUSE_X
}

#[no_mangle]
pub unsafe extern "C" fn mouse_get_y() -> i32 {
    MOUSE_Y
}

#[no_mangle]
pub unsafe extern "C" fn mouse_get_buttons() -> u8 {
    MOUSE_BUTTONS
}

#[no_mangle]
pub unsafe extern "C" fn mouse_take_moved() -> bool {
    let m = MOVED;
    MOVED = false;
    m
}
