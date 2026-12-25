// user/lib/libc.zig: minimal userland libc in Zig (strlen, strcmp, strncmp).
fn sys_write(fd: usize, buf: [*]const u8, len: usize) usize {
    return asm volatile ("syscall"
        : [ret] "={rax}" (-> usize),
        : [n] "{rax}" (@as(usize, 1)),
          [a1] "{rdi}" (fd),
          [a2] "{rsi}" (@intFromPtr(buf)),
          [a3] "{rdx}" (len),
        : .{ .rcx = true, .r11 = true, .memory = true });
}

pub export fn strlen(s: [*:0]const u8) callconv(.c) usize {
    var n: usize = 0;
    while (s[n] != 0) : (n += 1) {}
    return n;
}

pub export fn strcmp(a: [*:0]const u8, b: [*:0]const u8) callconv(.c) c_int {
    var i: usize = 0;
    while (a[i] != 0 and b[i] != 0 and a[i] == b[i]) : (i += 1) {}
    return @as(c_int, a[i]) - @as(c_int, b[i]);
}

pub export fn strncmp(a: [*:0]const u8, b: [*:0]const u8, n: usize) callconv(.c) c_int {
    var i: usize = 0;
    while (i < n) : (i += 1) {
        if (a[i] != b[i] or a[i] == 0) return @as(c_int, a[i]) - @as(c_int, b[i]);
    }
    return 0;
}

pub export fn strcpy(dst: [*]u8, src: [*:0]const u8) callconv(.c) [*]u8 {
    var i: usize = 0;
    while (src[i] != 0) : (i += 1) {
        dst[i] = src[i];
    }
    dst[i] = 0;
    return dst;
}

pub export fn strncpy(dst: [*]u8, src: [*:0]const u8, n: usize) callconv(.c) [*]u8 {
    var i: usize = 0;
    while (i < n and src[i] != 0) : (i += 1) dst[i] = src[i];
    while (i < n) : (i += 1) dst[i] = 0;
    return dst;
}

pub export fn strchr(s: [*:0]const u8, c: c_int) callconv(.c) ?[*]const u8 {
    var i: usize = 0;
    const ch: u8 = @intCast(@as(c_uint, @bitCast(c)) & 0xff);
    while (s[i] != 0) : (i += 1) {
        if (s[i] == ch) return s + i;
    }
    if (ch == 0) return s + i;
    return null;
}

pub export fn memset(dst: [*]u8, c: c_int, n: usize) callconv(.c) [*]u8 {
    const b: u8 = @intCast(@as(c_uint, @bitCast(c)) & 0xff);
    var i: usize = 0;
    while (i < n) : (i += 1) dst[i] = b;
    return dst;
}

pub export fn memcpy(dst: [*]u8, src: [*]const u8, n: usize) callconv(.c) [*]u8 {
    var i: usize = 0;
    while (i < n) : (i += 1) dst[i] = src[i];
    return dst;
}

pub export fn memcmp(a: [*]const u8, b: [*]const u8, n: usize) callconv(.c) c_int {
    var i: usize = 0;
    while (i < n) : (i += 1) {
        if (a[i] != b[i]) return @as(c_int, a[i]) - @as(c_int, b[i]);
    }
    return 0;
}

pub export fn atoi(s: [*:0]const u8) callconv(.c) c_int {
    var i: usize = 0;
    while (s[i] == ' ' or s[i] == '\t' or s[i] == '\n') : (i += 1) {}
    var sign: c_int = 1;
    if (s[i] == '-') {
        sign = -1;
        i += 1;
    } else if (s[i] == '+') {
        i += 1;
    }
    var val: c_int = 0;
    while (s[i] >= '0' and s[i] <= '9') : (i += 1) {
        val = val * 10 + @as(c_int, s[i] - '0');
    }
    return sign * val;
}

pub export fn putchar(c: c_int) callconv(.c) c_int {
    var ch: u8 = @intCast(@as(c_uint, @bitCast(c)) & 0xff);
    _ = sys_write(1, @ptrCast(&ch), 1);
    return c;
}

pub export fn puts(s: [*:0]const u8) callconv(.c) c_int {
    const n = strlen(s);
    _ = sys_write(1, s, n);
    const nl: [1]u8 = .{'\n'};
    _ = sys_write(1, &nl, 1);
    return @intCast(n + 1);
}

fn writeBuf(buf: []const u8) void {
    if (buf.len > 0) _ = sys_write(1, buf.ptr, buf.len);
}

fn printUint(val: u64, base: u64) void {
    var tmp: [32]u8 = undefined;
    var v = val;
    var i: usize = tmp.len;
    if (v == 0) {
        i -= 1;
        tmp[i] = '0';
    } else {
        while (v > 0) {
            i -= 1;
            const d: u8 = @intCast(v % base);
            tmp[i] = if (d < 10) ('0' + d) else ('a' + (d - 10));
            v /= base;
        }
    }
    writeBuf(tmp[i..]);
}

fn printInt(val: i64) void {
    if (val < 0) {
        const m: [1]u8 = .{'-'};
        writeBuf(&m);
        const u: u64 = @as(u64, @bitCast(@as(i64, 0) -% val));
        printUint(u, 10);
    } else {
        printUint(@intCast(val), 10);
    }
}

pub export fn printf(fmt: [*:0]const u8, ...) callconv(.c) c_int {
    // Minimal printf supporting %s %d %i %u %x %c %p %%
    var ap = @cVaStart();
    defer @cVaEnd(&ap);
    var i: usize = 0;
    var count: c_int = 0;
    while (fmt[i] != 0) : (i += 1) {
        if (fmt[i] != '%') {
            _ = sys_write(1, fmt + i, 1);
            count += 1;
            continue;
        }
        i += 1;
        const spec = fmt[i];
        if (spec == 0) break;
        switch (spec) {
            '%' => { const p: [1]u8 = .{'%'}; writeBuf(&p); count += 1; },
            's' => {
                const sarg = @cVaArg(&ap, [*:0]const u8);
                const n = strlen(sarg);
                _ = sys_write(1, sarg, n);
                count += @intCast(n);
            },
            'c' => { const cv = @cVaArg(&ap, c_int); _ = putchar(cv); count += 1; },
            'd', 'i' => { const v = @cVaArg(&ap, c_int); printInt(v); count += 1; },
            'u' => { const v = @cVaArg(&ap, c_uint); printUint(v, 10); count += 1; },
            'x' => { const v = @cVaArg(&ap, c_uint); printUint(v, 16); count += 1; },
            'p' => { const v = @cVaArg(&ap, usize); printUint(v, 16); count += 1; },
            else => { const p: [2]u8 = .{ '%', spec }; writeBuf(&p); count += 2; },
        }
    }
    return count;
}
