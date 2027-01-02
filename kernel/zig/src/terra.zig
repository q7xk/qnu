// kernel/zig/src/terra.zig: Terra desktop wallpaper generator (host-independent Zig).
// Base #13140D with two restrained olive/lime radial glows and a fine dot grid.
const BASE: u32 = 0x13140D;
const GLOW_A: u32 = 0xC3CD7C;
const GLOW_B: u32 = 0x8EA96B;
const DOT: u32 = 0xC3CD7C;

fn blend(dst: u32, src: u32, alpha: u32) u32 {
    if (alpha == 0) return dst & 0x00FFFFFF;
    if (alpha >= 255) return src & 0x00FFFFFF;
    const inv = 255 - alpha;
    const rb = (((dst & 0x00FF00FF) * inv + (src & 0x00FF00FF) * alpha + 0x00800080) >> 8) & 0x00FF00FF;
    const g = ((((dst >> 8) & 0xFF) * inv + ((src >> 8) & 0xFF) * alpha + 0x80) >> 8) & 0xFF;
    return rb | (g << 8);
}

pub export fn terra_wallpaper_zig(buf: [*]u32, width: u32, height: u32, stride: u32) callconv(.c) void {
    if (width == 0 or height == 0 or stride < width) return;

    const ax: i64 = @intCast(width * 38 / 100);
    const ay: i64 = @intCast(height * 30 / 100);
    const bx: i64 = @intCast(width * 82 / 100);
    const by: i64 = @intCast(height * 78 / 100);
    var r2: i64 = @intCast(width * 48 / 100);
    r2 *= r2;
    if (r2 < 1) r2 = 1;

    var y: u32 = 0;
    while (y < height) : (y += 1) {
        const dy_a: i64 = @as(i64, @intCast(y)) - ay;
        const dy_b: i64 = @as(i64, @intCast(y)) - by;
        const row = buf + y * stride;
        const dot_y = (y % 56) == 0;
        var x: u32 = 0;
        while (x < width) : (x += 1) {
            var col = BASE;
            const dx_a: i64 = @as(i64, @intCast(x)) - ax;
            const da2 = dx_a * dx_a + dy_a * dy_a;
            if (da2 < r2) {
                const f: u32 = @intCast(@divTrunc((r2 - da2) * 255, r2));
                const a = (16 * f * f) / (255 * 255);
                if (a > 0) col = blend(col, GLOW_A, a);
            }
            const dx_b: i64 = @as(i64, @intCast(x)) - bx;
            const db2 = dx_b * dx_b + dy_b * dy_b;
            if (db2 < r2) {
                const f: u32 = @intCast(@divTrunc((r2 - db2) * 255, r2));
                const a = (11 * f * f) / (255 * 255);
                if (a > 0) col = blend(col, GLOW_B, a);
            }
            if (dot_y and (x % 56) == 0) {
                col = blend(col, DOT, 18);
            }
            row[x] = col;
        }
    }
}
