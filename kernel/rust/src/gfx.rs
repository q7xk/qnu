// kernel/rust/src/gfx.rs: double-buffered 32-bit framebuffer graphics & compositor primitives.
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

static mut WALLPAPER: *mut u32 = core::ptr::null_mut();
static mut WALLPAPER_VALID: bool = false;
static mut STRIDE: usize = 0;

extern "C" {
    fn boot_info_get() -> *const BootInfo;
    fn kmalloc(size: usize) -> *mut u8;
    fn log_write(s: *const u8);
    fn log_printf(fmt: *const u8, ...);
}

#[inline(always)]
unsafe fn target_buf() -> *mut u32 {
    if !FB.back.is_null() {
        FB.back
    } else {
        FB.front
    }
}

#[inline(always)]
fn blend_argb(dst: u32, src: u32, a: u32) -> u32 {
    if a == 0 {
        return dst;
    }
    if a >= 255 {
        return src & 0x00FF_FFFF;
    }
    let inv = 255 - a;
    let rb = (((src & 0x00FF_00FF) * a) + ((dst & 0x00FF_00FF) * inv) + 0x0080_0080) >> 8;
    let g = ((((src >> 8) & 0xFF) * a) + (((dst >> 8) & 0xFF) * inv) + 0x80) >> 8;
    (rb & 0x00FF_00FF) | ((g & 0xFF) << 8)
}

#[inline(always)]
fn lerp_rgb(c0: u32, c1: u32, t: u32, max_t: u32) -> u32 {
    if max_t == 0 {
        return c0 & 0x00FF_FFFF;
    }
    let r0 = (c0 >> 16) & 0xFF;
    let g0 = (c0 >> 8) & 0xFF;
    let b0 = c0 & 0xFF;
    let r1 = (c1 >> 16) & 0xFF;
    let g1 = (c1 >> 8) & 0xFF;
    let b1 = c1 & 0xFF;
    let r = (r0 * (max_t - t) + r1 * t) / max_t;
    let g = (g0 * (max_t - t) + g1 * t) / max_t;
    let b = (b0 * (max_t - t) + b1 * t) / max_t;
    (r << 16) | (g << 8) | b
}

#[inline(always)]
unsafe fn span_fill_opaque(buf: *mut u32, y: i32, x0: i32, x1: i32, rgb: u32) {
    if y < 0 || y >= FB.height as i32 {
        return;
    }
    let sx = if x0 < 0 { 0 } else { x0 };
    let ex = if x1 > FB.width as i32 { FB.width as i32 } else { x1 };
    if sx >= ex {
        return;
    }
    let mut p = buf.add((y as usize) * STRIDE + sx as usize);
    let mut n = (ex - sx) as usize;
    while n > 0 {
        *p = rgb;
        p = p.add(1);
        n -= 1;
    }
}

#[inline(always)]
unsafe fn span_fill_alpha(buf: *mut u32, y: i32, x0: i32, x1: i32, argb: u32) {
    let a = (argb >> 24) & 0xFF;
    if a == 0 {
        return;
    }
    let rgb = argb & 0x00FF_FFFF;
    if a == 255 {
        span_fill_opaque(buf, y, x0, x1, rgb);
        return;
    }
    if y < 0 || y >= FB.height as i32 {
        return;
    }
    let sx = if x0 < 0 { 0 } else { x0 };
    let ex = if x1 > FB.width as i32 { FB.width as i32 } else { x1 };
    if sx >= ex {
        return;
    }
    let mut p = buf.add((y as usize) * STRIDE + sx as usize);
    let mut n = (ex - sx) as usize;
    while n > 0 {
        *p = blend_argb(*p, rgb, a);
        p = p.add(1);
        n -= 1;
    }
}

fn isqrt_u32(n: u32) -> u32 {
    if n == 0 {
        return 0;
    }
    let mut x = n;
    let mut y = (x + 1) / 2;
    while y < x {
        x = y;
        y = (x + n / x) / 2;
    }
    x
}

#[no_mangle]
pub unsafe extern "C" fn gfx_init() {
    let bi = boot_info_get();
    if bi.is_null()
        || (*bi).fb_addr.is_null()
        || (*bi).fb_width == 0
        || (*bi).fb_height == 0
        || (*bi).fb_bpp != 32
    {
        log_write(b"[GFX] no 32bpp framebuffer available\n\0".as_ptr());
        return;
    }
    FB.width = (*bi).fb_width;
    FB.height = (*bi).fb_height;
    FB.pitch = (*bi).fb_pitch;
    FB.bpp = (*bi).fb_bpp;
    FB.front = (*bi).fb_addr as *mut u32;
    STRIDE = (FB.pitch / 4) as usize;

    let bytes = (FB.pitch as usize) * (FB.height as usize);
    FB.back = kmalloc(bytes) as *mut u32;
    if !FB.back.is_null() {
        let mut i = 0usize;
        let words = bytes / 4;
        while i < words {
            *FB.back.add(i) = 0;
            i += 1;
        }
    }
    WALLPAPER = core::ptr::null_mut();
    WALLPAPER_VALID = false;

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
pub unsafe extern "C" fn gfx_width() -> u32 {
    FB.width
}

#[no_mangle]
pub unsafe extern "C" fn gfx_height() -> u32 {
    FB.height
}

#[no_mangle]
pub unsafe extern "C" fn gfx_get_back() -> *mut u32 {
    target_buf()
}

#[no_mangle]
pub unsafe extern "C" fn gfx_put_pixel(x: u32, y: u32, color: u32) {
    if x >= FB.width || y >= FB.height {
        return;
    }
    let target = target_buf();
    if target.is_null() {
        return;
    }
    *target.add((y as usize) * STRIDE + x as usize) = color & 0x00FF_FFFF;
}

#[no_mangle]
pub unsafe extern "C" fn gfx_blend_pixel(x: i32, y: i32, argb: u32) {
    if x < 0 || y < 0 || x >= FB.width as i32 || y >= FB.height as i32 {
        return;
    }
    let a = (argb >> 24) & 0xFF;
    if a == 0 {
        return;
    }
    let target = target_buf();
    if target.is_null() {
        return;
    }
    let p = target.add((y as usize) * STRIDE + x as usize);
    *p = blend_argb(*p, argb & 0x00FF_FFFF, a);
}

#[no_mangle]
pub unsafe extern "C" fn gfx_fill_rect(x: u32, y: u32, w: u32, h: u32, color: u32) {
    let target = target_buf();
    if target.is_null() || w == 0 || h == 0 {
        return;
    }
    let rgb = color & 0x00FF_FFFF;
    let x0 = x as i32;
    let x1 = x.saturating_add(w) as i32;
    let mut dy = 0u32;
    while dy < h {
        let yy = y.saturating_add(dy) as i32;
        if yy >= FB.height as i32 {
            break;
        }
        span_fill_opaque(target, yy, x0, x1, rgb);
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_fill_rect_alpha(x: i32, y: i32, w: i32, h: i32, argb: u32) {
    let target = target_buf();
    if target.is_null() || w <= 0 || h <= 0 {
        return;
    }
    let mut dy = 0;
    while dy < h {
        span_fill_alpha(target, y + dy, x, x + w, argb);
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_draw_rect(x: u32, y: u32, w: u32, h: u32, color: u32) {
    if w == 0 || h == 0 {
        return;
    }
    let target = target_buf();
    if target.is_null() {
        return;
    }
    let rgb = color & 0x00FF_FFFF;
    span_fill_opaque(target, y as i32, x as i32, (x + w) as i32, rgb);
    span_fill_opaque(target, (y + h - 1) as i32, x as i32, (x + w) as i32, rgb);
    let mut dy = 1u32;
    while dy + 1 < h {
        gfx_put_pixel(x, y + dy, rgb);
        gfx_put_pixel(x + w - 1, y + dy, rgb);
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
    let has_alpha = (color >> 24) != 0 && (color >> 24) != 255;
    loop {
        if has_alpha {
            gfx_blend_pixel(x0, y0, color);
        } else if x0 >= 0 && y0 >= 0 {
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
pub unsafe extern "C" fn gfx_fill_rounded_rect(x: i32, y: i32, w: i32, h: i32, mut r: i32, argb: u32) {
    let target = target_buf();
    if target.is_null() || w <= 0 || h <= 0 {
        return;
    }
    let a = (argb >> 24) & 0xFF;
    // Treat 0x00RRGGBB as opaque if caller passed RGB without alpha? No, keep explicit alpha convention.
    if a == 0 {
        return;
    }
    let max_r = if w < h { w / 2 } else { h / 2 };
    if r > max_r {
        r = max_r;
    }
    if r <= 0 {
        gfx_fill_rect_alpha(x, y, w, h, argb);
        return;
    }
    let r2 = (r * r) as u32;
    let mut dy = 0;
    while dy < h {
        let mut inset = 0;
        if dy < r {
            let cy = r - 1 - dy;
            let dx = isqrt_u32(r2.saturating_sub((cy * cy) as u32)) as i32;
            inset = r - dx;
        } else if dy >= h - r {
            let cy = dy - (h - r);
            let dx = isqrt_u32(r2.saturating_sub((cy * cy) as u32)) as i32;
            inset = r - dx;
        }
        span_fill_alpha(target, y + dy, x + inset, x + w - inset, argb);
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_stroke_rounded_rect(x: i32, y: i32, w: i32, h: i32, mut r: i32, argb: u32) {
    let target = target_buf();
    if target.is_null() || w <= 1 || h <= 1 {
        return;
    }
    let a = (argb >> 24) & 0xFF;
    if a == 0 {
        return;
    }
    let max_r = if w < h { w / 2 } else { h / 2 };
    if r > max_r {
        r = max_r;
    }
    if r < 0 {
        r = 0;
    }
    let r2 = (r * r) as u32;
    let mut prev_inset = r;
    let mut dy = 0;
    while dy < h {
        let mut inset = 0;
        if dy < r {
            let cy = r - 1 - dy;
            let dx = isqrt_u32(r2.saturating_sub((cy * cy) as u32)) as i32;
            inset = r - dx;
        } else if dy >= h - r {
            let cy = dy - (h - r);
            let dx = isqrt_u32(r2.saturating_sub((cy * cy) as u32)) as i32;
            inset = r - dx;
        }
        if dy == 0 || dy == h - 1 {
            span_fill_alpha(target, y + dy, x + inset, x + w - inset, argb);
        } else {
            let span_w = if prev_inset > inset {
                prev_inset - inset
            } else if inset > prev_inset {
                inset - prev_inset
            } else {
                1
            };
            let lx = if prev_inset < inset { prev_inset } else { inset };
            span_fill_alpha(target, y + dy, x + lx, x + lx + span_w, argb);
            span_fill_alpha(target, y + dy, x + w - lx - span_w, x + w - lx, argb);
        }
        prev_inset = inset;
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_fill_circle(cx: i32, cy: i32, r: i32, argb: u32) {
    let target = target_buf();
    if target.is_null() || r <= 0 {
        return;
    }
    let r2 = (r * r) as u32;
    let mut dy = -r;
    while dy <= r {
        let dx = isqrt_u32(r2.saturating_sub((dy * dy) as u32)) as i32;
        span_fill_alpha(target, cy + dy, cx - dx, cx + dx + 1, argb);
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_fill_gradient_v(x: i32, y: i32, w: i32, h: i32, top_rgb: u32, bot_rgb: u32) {
    let target = target_buf();
    if target.is_null() || w <= 0 || h <= 0 {
        return;
    }
    let max_t = if h > 1 { (h - 1) as u32 } else { 1 };
    let mut dy = 0;
    while dy < h {
        let c = lerp_rgb(top_rgb, bot_rgb, dy as u32, max_t);
        span_fill_opaque(target, y + dy, x, x + w, c);
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_fill_rounded_gradient_v(
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    mut r: i32,
    top_argb: u32,
    bot_argb: u32,
) {
    let target = target_buf();
    if target.is_null() || w <= 0 || h <= 0 {
        return;
    }
    let max_r = if w < h { w / 2 } else { h / 2 };
    if r > max_r {
        r = max_r;
    }
    if r < 0 {
        r = 0;
    }
    let r2 = (r * r) as u32;
    let max_t = if h > 1 { (h - 1) as u32 } else { 1 };
    let a0 = (top_argb >> 24) & 0xFF;
    let a1 = (bot_argb >> 24) & 0xFF;
    let mut dy = 0;
    while dy < h {
        let mut inset = 0;
        if dy < r {
            let cy = r - 1 - dy;
            let dx = isqrt_u32(r2.saturating_sub((cy * cy) as u32)) as i32;
            inset = r - dx;
        } else if dy >= h - r {
            let cy = dy - (h - r);
            let dx = isqrt_u32(r2.saturating_sub((cy * cy) as u32)) as i32;
            inset = r - dx;
        }
        let c = lerp_rgb(top_argb, bot_argb, dy as u32, max_t);
        let a = (a0 * (max_t - dy as u32) + a1 * dy as u32) / max_t;
        span_fill_alpha(target, y + dy, x + inset, x + w - inset, (a << 24) | c);
        dy += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_draw_shadow(x: i32, y: i32, w: i32, h: i32, r: i32, spread: i32, max_alpha: u8) {
    if spread <= 0 || max_alpha == 0 {
        return;
    }
    let mut i = spread;
    while i >= 1 {
        let step_a = ((max_alpha as u32) * ((spread - i + 1) as u32)) / ((spread as u32) * (spread as u32));
        if step_a > 0 {
            let off_y = (i / 2).max(1);
            gfx_fill_rounded_rect(x - i, y - i / 2 + off_y, w + i * 2, h + i * 2 - i / 2, r + i / 2, step_a << 24);
        }
        i -= 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_save_wallpaper() {
    let target = target_buf();
    if target.is_null() || FB.width == 0 || FB.height == 0 {
        return;
    }
    let bytes = (FB.pitch as usize) * (FB.height as usize);
    if WALLPAPER.is_null() {
        WALLPAPER = kmalloc(bytes) as *mut u32;
    }
    if WALLPAPER.is_null() {
        WALLPAPER_VALID = false;
        return;
    }
    let qwords = bytes / 8;
    let src = target as *const u64;
    let dst = WALLPAPER as *mut u64;
    let mut i = 0usize;
    while i < qwords {
        *dst.add(i) = *src.add(i);
        i += 1;
    }
    WALLPAPER_VALID = true;
}

#[no_mangle]
pub unsafe extern "C" fn gfx_restore_wallpaper() -> bool {
    let target = target_buf();
    if !WALLPAPER_VALID || WALLPAPER.is_null() || target.is_null() {
        return false;
    }
    let qwords = ((FB.pitch as usize) * (FB.height as usize)) / 8;
    let src = WALLPAPER as *const u64;
    let dst = target as *mut u64;
    let mut i = 0usize;
    while i < qwords {
        *dst.add(i) = *src.add(i);
        i += 1;
    }
    true
}

#[no_mangle]
pub unsafe extern "C" fn gfx_clear_wallpaper() {
    WALLPAPER_VALID = false;
}

#[no_mangle]
pub unsafe extern "C" fn gfx_swap() {
    if FB.front.is_null() || FB.back.is_null() {
        return;
    }
    let qwords = ((FB.pitch as usize) * (FB.height as usize)) / 8;
    let src = FB.back as *const u64;
    let dst = FB.front as *mut u64;
    let mut i = 0usize;
    while i < qwords {
        core::ptr::write_volatile(dst.add(i), *src.add(i));
        i += 1;
    }
}

#[no_mangle]
pub unsafe extern "C" fn gfx_swap_rect(x: i32, y: i32, w: i32, h: i32) {
    if FB.front.is_null() || FB.back.is_null() || w <= 0 || h <= 0 {
        return;
    }
    let x0 = if x < 0 { 0 } else { x } as usize;
    let y0 = if y < 0 { 0 } else { y } as usize;
    let x1 = if x + w > FB.width as i32 { FB.width as i32 } else { x + w } as usize;
    let y1 = if y + h > FB.height as i32 { FB.height as i32 } else { y + h } as usize;
    if x0 >= x1 || y0 >= y1 {
        return;
    }
    let mut yy = y0;
    while yy < y1 {
        let base = yy * STRIDE;
        let mut xx = x0;
        while xx < x1 {
            core::ptr::write_volatile(FB.front.add(base + xx), *FB.back.add(base + xx));
            xx += 1;
        }
        yy += 1;
    }
}
