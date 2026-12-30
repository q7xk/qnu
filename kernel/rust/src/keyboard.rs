// kernel/rust/src/keyboard.rs: PS/2 keyboard IRQ handler and init with full 8042 draining.
use crate::abi::inb;

static mut SHIFT: bool = false;
static mut CAPS: bool = false;
static mut EXT: bool = false;

extern "C" {
    fn shell_input_char(c: i8);
    fn mouse_handle_byte(b: u8);
}

const MAP: [u8; 128] = {
    let base: [u8; 59] = [
        0, 27, b'1', b'2', b'3', b'4', b'5', b'6', b'7', b'8', b'9', b'0', b'-', b'=', 8, b'\t',
        b'q', b'w', b'e', b'r', b't', b'y', b'u', b'i', b'o', b'p', b'[', b']', b'\n', 0, b'a', b's',
        b'd', b'f', b'g', b'h', b'j', b'k', b'l', b';', b'\'', b'`', 0, b'\\', b'z', b'x', b'c', b'v',
        b'b', b'n', b'm', b',', b'.', b'/', 0, b'*', 0, b' ', 0,
    ];
    let mut out = [0u8; 128];
    let mut i = 0;
    while i < 59 {
        out[i] = base[i];
        i += 1;
    }
    out
};

const MAP_SHIFT: [u8; 128] = {
    let base: [u8; 59] = [
        0, 27, b'!', b'@', b'#', b'$', b'%', b'^', b'&', b'*', b'(', b')', b'_', b'+', 8, b'\t',
        b'Q', b'W', b'E', b'R', b'T', b'Y', b'U', b'I', b'O', b'P', b'{', b'}', b'\n', 0, b'A', b'S',
        b'D', b'F', b'G', b'H', b'J', b'K', b'L', b':', b'"', b'~', 0, b'|', b'Z', b'X', b'C', b'V',
        b'B', b'N', b'M', b'<', b'>', b'?', 0, b'*', 0, b' ', 0,
    ];
    let mut out = [0u8; 128];
    let mut i = 0;
    while i < 59 {
        out[i] = base[i];
        i += 1;
    }
    out
};

unsafe fn handle_scancode(sc: u8) {
    if sc == 0xE0 {
        EXT = true;
        return;
    }
    if sc == 0x2A || sc == 0x36 {
        SHIFT = true;
        EXT = false;
        return;
    }
    if sc == 0xAA || sc == 0xB6 {
        SHIFT = false;
        EXT = false;
        return;
    }
    if sc == 0x3A {
        CAPS = !CAPS;
        EXT = false;
        return;
    }
    if (sc & 0x80) != 0 || EXT {
        EXT = false;
        return;
    }
    if (sc as usize) < 128 {
        let mut c = if SHIFT { MAP_SHIFT[sc as usize] } else { MAP[sc as usize] };
        if c >= b'a' && c <= b'z' && CAPS {
            c = c - b'a' + b'A';
        } else if c >= b'A' && c <= b'Z' && CAPS {
            c = c - b'A' + b'a';
        }
        if c != 0 {
            shell_input_char(c as i8);
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn keyboard_irq() {
    // Drain the entire 8042 output buffer so edge-triggered IRQ1 never stalls on real hardware.
    let mut guard: u32 = 0;
    while guard < 64 {
        let status = inb(0x64);
        if (status & 0x01) == 0 {
            break;
        }
        let data = inb(0x60);
        if (status & 0x20) != 0 {
            mouse_handle_byte(data);
        } else {
            handle_scancode(data);
        }
        guard += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn keyboard_init() {
    SHIFT = false;
    CAPS = false;
    EXT = false;
    // Drain any stale scancodes left in the 8042 buffer by firmware/bootloader.
    let mut guard: u32 = 0;
    while guard < 64 && (inb(0x64) & 0x01) != 0 {
        let _ = inb(0x60);
        guard += 1;
    }
}
