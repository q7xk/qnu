// kernel/rust/src/keyboard.rs: PS/2 keyboard IRQ handler with multi-layout support and key event queue.
use crate::abi::inb;

static mut SHIFT: bool = false;
static mut CTRL: bool = false;
static mut CAPS: bool = false;
static mut EXT: bool = false;
static mut GUI_CAPTURE: bool = false;
static mut ACTIVE_LAYOUT: u32 = 0;

// Key event ring buffer for the graphical UI.
// Values: 0 = empty, 1..0xFFFF = Unicode codepoint, >= 0x100000 = special navigation key.
pub const KEY_UP: u32 = 0x100001;
pub const KEY_DOWN: u32 = 0x100002;
pub const KEY_LEFT: u32 = 0x100003;
pub const KEY_RIGHT: u32 = 0x100004;
pub const KEY_PGUP: u32 = 0x100005;
pub const KEY_PGDN: u32 = 0x100006;
pub const KEY_HOME: u32 = 0x100007;
pub const KEY_END: u32 = 0x100008;
pub const KEY_DEL: u32 = 0x100009;

const QCAP: usize = 64;
static mut KEY_Q: [u32; QCAP] = [0; QCAP];
static mut Q_HEAD: usize = 0;
static mut Q_TAIL: usize = 0;

extern "C" {
    fn shell_input_char(c: i8);
    fn mouse_handle_byte(b: u8);
}

const LAYOUT_COUNT: usize = 8;
const LAYOUT_CODES: [&[u8]; LAYOUT_COUNT] = [
    b"US\0", b"TRQ\0", b"TRF\0", b"DE\0", b"FR\0", b"GB\0", b"ES\0", b"IT\0",
];
const LAYOUT_LABELS: [&[u8]; LAYOUT_COUNT] = [
    b"US - English (QWERTY)\0",
    "TRQ - Türkçe Q\0".as_bytes(),
    "TRF - Türkçe F\0".as_bytes(),
    b"DE - Deutsch (QWERTZ)\0",
    "FR - Français (AZERTY)\0".as_bytes(),
    b"GB - United Kingdom\0",
    "ES - Español\0".as_bytes(),
    b"IT - Italiano\0",
];

// Base US scancode set 1 mapping (Unicode codepoints).
const US_BASE: [u16; 59] = [
    0, 27, b'1' as u16, b'2' as u16, b'3' as u16, b'4' as u16, b'5' as u16, b'6' as u16,
    b'7' as u16, b'8' as u16, b'9' as u16, b'0' as u16, b'-' as u16, b'=' as u16, 8, b'\t' as u16,
    b'q' as u16, b'w' as u16, b'e' as u16, b'r' as u16, b't' as u16, b'y' as u16, b'u' as u16, b'i' as u16,
    b'o' as u16, b'p' as u16, b'[' as u16, b']' as u16, b'\n' as u16, 0, b'a' as u16, b's' as u16,
    b'd' as u16, b'f' as u16, b'g' as u16, b'h' as u16, b'j' as u16, b'k' as u16, b'l' as u16, b';' as u16,
    b'\'' as u16, b'`' as u16, 0, b'\\' as u16, b'z' as u16, b'x' as u16, b'c' as u16, b'v' as u16,
    b'b' as u16, b'n' as u16, b'm' as u16, b',' as u16, b'.' as u16, b'/' as u16, 0, b'*' as u16,
    0, b' ' as u16, 0,
];

const US_SHIFT: [u16; 59] = [
    0, 27, b'!' as u16, b'@' as u16, b'#' as u16, b'$' as u16, b'%' as u16, b'^' as u16,
    b'&' as u16, b'*' as u16, b'(' as u16, b')' as u16, b'_' as u16, b'+' as u16, 8, b'\t' as u16,
    b'Q' as u16, b'W' as u16, b'E' as u16, b'R' as u16, b'T' as u16, b'Y' as u16, b'U' as u16, b'I' as u16,
    b'O' as u16, b'P' as u16, b'{' as u16, b'}' as u16, b'\n' as u16, 0, b'A' as u16, b'S' as u16,
    b'D' as u16, b'F' as u16, b'G' as u16, b'H' as u16, b'J' as u16, b'K' as u16, b'L' as u16, b':' as u16,
    b'"' as u16, b'~' as u16, 0, b'|' as u16, b'Z' as u16, b'X' as u16, b'C' as u16, b'V' as u16,
    b'B' as u16, b'N' as u16, b'M' as u16, b'<' as u16, b'>' as u16, b'?' as u16, 0, b'*' as u16,
    0, b' ' as u16, 0,
];

fn map_scancode(layout: u32, sc: usize, shift: bool) -> u16 {
    if sc >= 59 {
        return 0;
    }
    let mut c = if shift { US_SHIFT[sc] } else { US_BASE[sc] };
    match layout {
        1 => {
            // Turkish Q (TRQ)
            c = match (sc, shift) {
                (0x0C, false) => b'*' as u16,
                (0x0C, true) => b'?' as u16,
                (0x0D, false) => b'-' as u16,
                (0x0D, true) => b'_' as u16,
                (0x1A, false) => 0x011F, // ğ
                (0x1A, true) => 0x011E,  // Ğ
                (0x1B, false) => 0x00FC, // ü
                (0x1B, true) => 0x00DC,  // Ü
                (0x27, false) => 0x015F, // ş
                (0x27, true) => 0x015E,  // Ş
                (0x28, false) => b'i' as u16,
                (0x28, true) => 0x0130,  // İ
                (0x17, false) => 0x0131, // ı
                (0x17, true) => b'I' as u16,
                (0x33, false) => 0x00F6, // ö
                (0x33, true) => 0x00D6,  // Ö
                (0x34, false) => 0x00E7, // ç
                (0x34, true) => 0x00C7,  // Ç
                (0x35, false) => b'.' as u16,
                (0x35, true) => b':' as u16,
                (0x29, false) => b'"' as u16,
                (0x29, true) => 0x00E9,  // é
                (0x03, true) => b'\'' as u16,
                (0x04, true) => b'^' as u16,
                (0x05, true) => b'+' as u16,
                (0x07, true) => b'&' as u16,
                (0x08, true) => b'/' as u16,
                (0x09, true) => b'(' as u16,
                (0x0A, true) => b')' as u16,
                (0x0B, true) => b'=' as u16,
                _ => c,
            };
        }
        2 => {
            // Turkish F (TRF)
            c = match (sc, shift) {
                (0x10, false) => b'f' as u16, (0x10, true) => b'F' as u16,
                (0x11, false) => b'g' as u16, (0x11, true) => b'G' as u16,
                (0x12, false) => 0x011F,     (0x12, true) => 0x011E,
                (0x13, false) => 0x0131,     (0x13, true) => b'I' as u16,
                (0x14, false) => b'o' as u16, (0x14, true) => b'O' as u16,
                (0x15, false) => b'd' as u16, (0x15, true) => b'D' as u16,
                (0x16, false) => b'r' as u16, (0x16, true) => b'R' as u16,
                (0x17, false) => b'n' as u16, (0x17, true) => b'N' as u16,
                (0x18, false) => b'h' as u16, (0x18, true) => b'H' as u16,
                (0x19, false) => b'p' as u16, (0x19, true) => b'P' as u16,
                (0x1A, false) => b'q' as u16, (0x1A, true) => b'Q' as u16,
                (0x1B, false) => b'w' as u16, (0x1B, true) => b'W' as u16,
                (0x1E, false) => b'u' as u16, (0x1E, true) => b'U' as u16,
                (0x1F, false) => b'i' as u16, (0x1F, true) => 0x0130,
                (0x20, false) => b'e' as u16, (0x20, true) => b'E' as u16,
                (0x21, false) => b'a' as u16, (0x21, true) => b'A' as u16,
                (0x22, false) => 0x00FC,     (0x22, true) => 0x00DC,
                (0x23, false) => b't' as u16, (0x23, true) => b'T' as u16,
                (0x24, false) => b'k' as u16, (0x24, true) => b'K' as u16,
                (0x25, false) => b'm' as u16, (0x25, true) => b'M' as u16,
                (0x26, false) => b'l' as u16, (0x26, true) => b'L' as u16,
                (0x27, false) => b'y' as u16, (0x27, true) => b'Y' as u16,
                (0x28, false) => 0x015F,     (0x28, true) => 0x015E,
                (0x2C, false) => b'j' as u16, (0x2C, true) => b'J' as u16,
                (0x2D, false) => 0x00F6,     (0x2D, true) => 0x00D6,
                (0x2E, false) => b'v' as u16, (0x2E, true) => b'V' as u16,
                (0x2F, false) => b'c' as u16, (0x2F, true) => b'C' as u16,
                (0x30, false) => 0x00E7,     (0x30, true) => 0x00C7,
                (0x31, false) => b'z' as u16, (0x31, true) => b'Z' as u16,
                (0x32, false) => b's' as u16, (0x32, true) => b'S' as u16,
                (0x33, false) => b'b' as u16, (0x33, true) => b'B' as u16,
                (0x34, false) => b'.' as u16, (0x34, true) => b':' as u16,
                (0x35, false) => b',' as u16, (0x35, true) => b';' as u16,
                _ => c,
            };
        }
        3 => {
            // German QWERTZ (DE)
            c = match (sc, shift) {
                (0x15, false) => b'z' as u16, (0x15, true) => b'Z' as u16,
                (0x2C, false) => b'y' as u16, (0x2C, true) => b'Y' as u16,
                (0x1A, false) => 0x00FC,     (0x1A, true) => 0x00DC,
                (0x27, false) => 0x00F6,     (0x27, true) => 0x00D6,
                (0x28, false) => 0x00E4,     (0x28, true) => 0x00C4,
                (0x0C, false) => 0x00DF,     (0x0C, true) => b'?' as u16,
                (0x35, false) => b'-' as u16, (0x35, true) => b'_' as u16,
                _ => c,
            };
        }
        4 => {
            // French AZERTY (FR)
            c = match (sc, shift) {
                (0x10, false) => b'a' as u16, (0x10, true) => b'A' as u16,
                (0x11, false) => b'z' as u16, (0x11, true) => b'Z' as u16,
                (0x1E, false) => b'q' as u16, (0x1E, true) => b'Q' as u16,
                (0x27, false) => b'm' as u16, (0x27, true) => b'M' as u16,
                (0x2C, false) => b'w' as u16, (0x2C, true) => b'W' as u16,
                (0x32, false) => b',' as u16, (0x32, true) => b'?' as u16,
                (0x33, false) => b';' as u16, (0x33, true) => b'.' as u16,
                (0x34, false) => b':' as u16, (0x34, true) => b'/' as u16,
                _ => c,
            };
        }
        5 => {
            // UK QWERTY (GB)
            c = match (sc, shift) {
                (0x03, true) => b'"' as u16,
                (0x04, true) => 0x00A3, // £
                (0x28, true) => b'@' as u16,
                (0x2B, false) => b'#' as u16, (0x2B, true) => b'~' as u16,
                _ => c,
            };
        }
        6 => {
            // Spanish (ES)
            c = match (sc, shift) {
                (0x27, false) => 0x00F1, (0x27, true) => 0x00D1, // ñ / Ñ
                (0x35, false) => b'-' as u16, (0x35, true) => b'_' as u16,
                _ => c,
            };
        }
        7 => {
            // Italian (IT)
            c = match (sc, shift) {
                (0x27, false) => 0x00F2, (0x27, true) => 0x00E7,
                (0x28, false) => 0x00E0, (0x28, true) => 0x00B0,
                (0x35, false) => b'-' as u16, (0x35, true) => b'_' as u16,
                _ => c,
            };
        }
        _ => {}
    }
    c
}

unsafe fn push_key(code: u32) {
    let next = (Q_HEAD + 1) % QCAP;
    if next != Q_TAIL {
        KEY_Q[Q_HEAD] = code;
        Q_HEAD = next;
    }
}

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
    if sc == 0x1D {
        CTRL = true;
        EXT = false;
        return;
    }
    if sc == 0x3A {
        CAPS = !CAPS;
        EXT = false;
        return;
    }
    if (sc & 0x80) != 0 {
        if sc == 0x9D {
            CTRL = false;
        }
        EXT = false;
        return;
    }
    if EXT {
        EXT = false;
        let special = match sc {
            0x48 => KEY_UP,
            0x50 => KEY_DOWN,
            0x4B => KEY_LEFT,
            0x4D => KEY_RIGHT,
            0x49 => KEY_PGUP,
            0x51 => KEY_PGDN,
            0x47 => KEY_HOME,
            0x4F => KEY_END,
            0x53 => KEY_DEL,
            _ => 0,
        };
        if special != 0 {
            push_key(special);
        }
        return;
    }
    let mut c = map_scancode(ACTIVE_LAYOUT, sc as usize, SHIFT);
    if c >= b'a' as u16 && c <= b'z' as u16 && CAPS {
        c = c - b'a' as u16 + b'A' as u16;
    } else if c >= b'A' as u16 && c <= b'Z' as u16 && CAPS {
        c = c - b'A' as u16 + b'a' as u16;
    }
    if c != 0 {
        if GUI_CAPTURE {
            /* Ctrl+letter yields ASCII control codes (Ctrl+S = 0x13, Ctrl+O = 0x0F, ...). */
            let key = if CTRL && ((c >= b'a' as u16 && c <= b'z' as u16) ||
                                  (c >= b'A' as u16 && c <= b'Z' as u16)) {
                (c & 0x1F) as u32
            } else {
                c as u32
            };
            push_key(key);
        } else if c < 128 {
            shell_input_char(c as u8 as i8);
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
    CTRL = false;
    CAPS = false;
    EXT = false;
    Q_HEAD = 0;
    Q_TAIL = 0;
    // Drain any stale scancodes left in the 8042 buffer by firmware/bootloader.
    let mut guard: u32 = 0;
    while guard < 64 && (inb(0x64) & 0x01) != 0 {
        let _ = inb(0x60);
        guard += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn kbd_set_gui_capture(enabled: bool) {
    GUI_CAPTURE = enabled;
}

#[no_mangle]
pub unsafe extern "C" fn kbd_pop_key() -> u32 {
    if Q_HEAD == Q_TAIL {
        return 0;
    }
    let k = KEY_Q[Q_TAIL];
    Q_TAIL = (Q_TAIL + 1) % QCAP;
    k
}

#[no_mangle]
pub unsafe extern "C" fn kbd_set_layout(idx: u32) {
    if (idx as usize) < LAYOUT_COUNT {
        ACTIVE_LAYOUT = idx;
    }
}

#[no_mangle]
pub unsafe extern "C" fn kbd_get_layout() -> u32 {
    ACTIVE_LAYOUT
}

#[no_mangle]
pub extern "C" fn kbd_layout_count() -> u32 {
    LAYOUT_COUNT as u32
}

#[no_mangle]
pub extern "C" fn kbd_layout_code(idx: u32) -> *const u8 {
    let i = if (idx as usize) < LAYOUT_COUNT { idx as usize } else { 0 };
    LAYOUT_CODES[i].as_ptr()
}

#[no_mangle]
pub extern "C" fn kbd_layout_label(idx: u32) -> *const u8 {
    let i = if (idx as usize) < LAYOUT_COUNT { idx as usize } else { 0 };
    LAYOUT_LABELS[i].as_ptr()
}
