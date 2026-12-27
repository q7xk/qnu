// kernel/rust/src/gfx.rs: framebuffer graphics primitives (gfx_init, gfx_get_fb, gfx_put_pixel).
use crate::abi::BootInfo;

#[repr(C)]
pub struct GfxFb {
    pub width: u32,
    pub height: u32,
    pub pitch: u32,
    pub bpp: u32,
    pub front: *mut u32,
    pub back: *mut u32,
}

static mut FB: GfxFb = GfxFb {
    width: 0,
    height: 0,
    pitch: 0,
    bpp: 0,
    front: core::ptr::null_mut(),
    back: core::ptr::null_mut(),
};

extern "C" {
    fn boot_info_get() -> *const BootInfo;
    fn kmalloc(size: usize) -> *mut u8;
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

#[no_mangle]
pub unsafe extern "C" fn gfx_init() {
    let bi = boot_info_get();
    if bi.is_null()
        || (*bi).fb_addr.is_null()
        || (*bi).fb_width == 0
        || (*bi).fb_height == 0
    {
        log_write(b"[GFX] no framebuffer available\n\0".as_ptr());
        return;
    }
    FB.width = (*bi).fb_width;
    FB.height = (*bi).fb_height;
    FB.pitch = (*bi).fb_pitch;
    FB.bpp = (*bi).fb_bpp;
    FB.front = (*bi).fb_addr as *mut u32;
    let bytes = (*bi).fb_pitch as u64 * (*bi).fb_height as u64;
    FB.back = kmalloc(bytes as usize) as *mut u32;
    if !FB.back.is_null() {
        let mut i: u64 = 0;
        while i < bytes / 4 {
            *FB.back.add(i as usize) = 0;
            i += 1;
        }
    }
    log_printf(
        b"[OK] GFX initialized %ux%u bpp=%u\n\0".as_ptr(),
        FB.width,
        FB.height,
        FB.bpp,
    );
}

#[no_mangle]
pub unsafe extern "C" fn gfx_get_fb() -> *mut GfxFb {
    &mut FB
}

#[no_mangle]
pub unsafe extern "C" fn gfx_put_pixel(x: u32, y: u32, color: u32) {
    if x >= FB.width || y >= FB.height {
        return;
    }
    let target = if !FB.back.is_null() {
        FB.back
    } else {
        FB.front
    };
    if target.is_null() {
        return;
    }
    *target.add((y * (FB.pitch / 4) + x) as usize) = color;
}

#[no_mangle]
pub unsafe extern "C" fn gfx_fill_rect(x: u32, y: u32, w: u32, h: u32, color: u32) {
    let mut dy: u32 = 0;
    while dy < h {
        let mut dx: u32 = 0;
        while dx < w {
            gfx_put_pixel(x + dx, y + dy, color);
            dx += 1;
        }
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_draw_rect(x: u32, y: u32, w: u32, h: u32, color: u32) {
    if w == 0 || h == 0 {
        return;
    }
    let mut dx: u32 = 0;
    while dx < w {
        gfx_put_pixel(x + dx, y, color);
        gfx_put_pixel(x + dx, y + h - 1, color);
        dx += 1;
    }
    let mut dy: u32 = 0;
    while dy < h {
        gfx_put_pixel(x, y + dy, color);
        gfx_put_pixel(x + w - 1, y + dy, color);
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_draw_line(mut x0: i32, mut y0: i32, x1: i32, y1: i32, color: u32) {
    let dx = if x1 > x0 { x1 - x0 } else { x0 - x1 };
    let sx = if x0 < x1 { 1 } else { -1 };
    let dy = -(if y1 > y0 { y1 - y0 } else { y0 - y1 });
    let sy = if y0 < y1 { 1 } else { -1 };
    let mut err = dx + dy;
    loop {
        if x0 >= 0 && y0 >= 0 {
            gfx_put_pixel(x0 as u32, y0 as u32, color);
        }
        if x0 == x1 && y0 == y1 {
            break;
        }
        let e2 = 2 * err;
        if e2 >= dy {
            err += dy;
            x0 += sx;
        }
        if e2 <= dx {
            err += dx;
            y0 += sy;
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_swap() {
    if FB.front.is_null() || FB.back.is_null() {
        return;
    }
    let words = ((FB.pitch as u64 * FB.height as u64) / 4) as usize;
    let mut i: usize = 0;
    while i < words {
        *FB.front.add(i) = *FB.back.add(i);
        i += 1;
    }
}
