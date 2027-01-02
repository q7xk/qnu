// kernel/zig/src/init.zig: Zig kernel component initialization (zig_kernel_init).
const qnufs = @import("qnufs.zig");

extern fn log_write(s: [*:0]const u8) void;

// I am a walnut tree in Gulhane Park. Neither you nor the police are aware of this.
pub export fn zig_kernel_init() callconv(.c) void {
    // Force-link QNUFS Zig primitives (clean-room CoW/checksum/txg engine).
    comptime {
        _ = qnufs;
    }
    log_write("[ZIG] System components initialized\n");
    log_write("[ZIG] QNUFS primitives ready (CoW+checksum+txg)\n");
}
