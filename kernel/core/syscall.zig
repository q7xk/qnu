// kernel/core/syscall.zig: POSIX-like syscall dispatch in Zig (syscall_init, syscall_set_kernel_rsp, syscall_dispatch).
const MAX_FD: usize = 32;
const PIPE_BUF: usize = 1024;

const QNU_FD_FILE: c_int = 1;
const QNU_FD_PIPE_R: c_int = 2;
const QNU_FD_PIPE_W: c_int = 3;

const VFS_FILE: u32 = 1;
const VFS_DIR: u32 = 2;
const VFS_DEV: u32 = 16;

const VM_READ: u64 = 1;
const VM_WRITE: u64 = 2;
const VM_USER: u64 = 8;

const QNU_S_IFDIR: u32 = 0o040000;
const QNU_S_IFREG: u32 = 0o100000;
const QNU_S_IFCHR: u32 = 0o020000;

const MSR_EFER: u32 = 0xC0000080;
const MSR_STAR: u32 = 0xC0000081;
const MSR_LSTAR: u32 = 0xC0000082;
const MSR_SFMASK: u32 = 0xC0000084;
const MSR_FS_BASE: u32 = 0xC0000100;
const MSR_GS_BASE: u32 = 0xC0000101;

const USER_LIMIT: u64 = 0x0000800000000000;

const QnuBootInfo = extern struct {
    memory_map_entries: u64,
    usable_memory: u64,
    total_memory: u64,
    hhdm_offset: u64,
    kernel_phys: u64,
    kernel_virt: u64,
    fb_width: u32,
    fb_height: u32,
    fb_pitch: u32,
    fb_bpp: u32,
    fb_addr: ?*anyopaque,
};

const VfsNode = extern struct {
    name: [64]u8,
    node_type: u32,
    flags: u32,
    size: u64,
    data: ?[*]u8,
    cap: u32,
    checksum: u32,
    parent: ?*VfsNode,
    children: ?*VfsNode,
    next: ?*VfsNode,
    refcount: u32,
};

const ProcFd = extern struct {
    node: ?*VfsNode,
    off: u64,
    used: bool,
    fd_type: c_int,
    pipe: ?*anyopaque,
};

const ProcState = enum(u32) {
    unused = 0,
    ready = 1,
    running = 2,
    sleeping = 3,
    zombie = 4,
};

const Proc = extern struct {
    pid: c_int,
    ppid: c_int,
    uid: u32,
    gid: u32,
    state: ProcState,
    name: [32]u8,
    entry: u64,
    user_rsp: u64,
    kernel_rsp: u64,
    kernel_stack: u64,
    brk: u64,
    brk_base: u64,
    cr3: u64,
    task_slot: c_int,
    wait_pid: c_int,
    fds: [MAX_FD]ProcFd,
    cwd: [128]u8,
    sig_handlers: [32]u64,
    pending_sigs: u32,
    sig_frame: u64,
    sigmask: u64,
    futex_addr: u64,
    clear_child_tid: u64,
    fs_base: u64,
    gs_base: u64,
    umask: u32,
    exit_code: c_int,
    waited: c_int,
};

const Pipe = extern struct {
    buf: [PIPE_BUF]u8,
    r: u32,
    w: u32,
    count: u32,
    readers: c_int,
    writers: c_int,
};

const QnuStat = extern struct {
    dev: u64,
    ino: u64,
    nlink: u64,
    mode: u32,
    uid: u32,
    gid: u32,
    pad: u32,
    rdev: u64,
    size: i64,
    blksize: i64,
    blocks: i64,
    atime: i64,
    mtime: i64,
    ctime: i64,
    unused: [3]i64,
};

const QnuTimespec = extern struct {
    tv_sec: i64,
    tv_nsec: i64,
};

const QnuTimeval = extern struct {
    tv_sec: i64,
    tv_usec: i64,
};

const QnuPollFd = extern struct {
    fd: c_int,
    events: i16,
    revents: i16,
};

const QnuWinsize = extern struct {
    row: u16,
    col: u16,
    xp: u16,
    yp: u16,
};

const QnuSysinfo = extern struct {
    uptime: i64,
    loads: [3]u64,
    totalram: u64,
    freeram: u64,
    sharedram: u64,
    bufferram: u64,
    totalswap: u64,
    freeswap: u64,
    procs: u16,
    pad: u16,
    totalhigh: u64,
    freehigh: u64,
    mem_unit: u32,
    _padding: [4]u8,
};

const QnuUtsname = extern struct {
    sysname: [65]u8,
    nodename: [65]u8,
    release: [65]u8,
    version: [65]u8,
    machine: [65]u8,
};

extern fn syscall_entry() callconv(.c) void;
extern fn boot_info_get() callconv(.c) *const QnuBootInfo;
extern fn log_ok(msg: [*:0]const u8) callconv(.c) void;
extern fn log_write(s: [*:0]const u8) callconv(.c) void;
extern fn pit_get_ticks() callconv(.c) u64;
extern fn rtc_unix_epoch() callconv(.c) i64;
extern fn random_bytes(buf: ?*anyopaque, len: usize) callconv(.c) usize;
extern fn qnu_socket(domain: c_int, sock_type: c_int, protocol: c_int) callconv(.c) c_int;
extern fn qnu_bind(fd: c_int, ip: u32, port: u16) callconv(.c) c_int;
extern fn qnu_connect(fd: c_int, ip: u32, port: u16) callconv(.c) c_int;
extern fn qnu_sendto(fd: c_int, buf: ?*const anyopaque, len: u16, dst_ip: u32, dst_port: u16) callconv(.c) c_int;
extern fn qnu_recvfrom(fd: c_int, buf: ?*anyopaque, max_len: u16, src_ip: ?*u32, src_port: ?*u16) callconv(.c) c_int;
extern fn devfs_read(name: [*]const u8, name_len: usize, buf: ?*anyopaque, len: usize, off: u64) callconv(.c) i64;
extern fn devfs_write(name: [*]const u8, name_len: usize, buf: ?*const anyopaque, len: usize, off: u64) callconv(.c) i64;
extern fn qnu_sysinfo(out: ?*anyopaque) callconv(.c) c_int;

extern fn kmalloc(size: usize) callconv(.c) ?*anyopaque;
extern fn kfree(ptr: ?*anyopaque) callconv(.c) void;
extern fn pmm_alloc_page() callconv(.c) ?*anyopaque;
extern fn vmm_map_to(pml4_root: [*]u64, virt: u64, phys: u64, flags: u64) callconv(.c) void;
extern fn vmm_pte_flags(prot: u64) callconv(.c) u64;
extern fn vmm_find_free(cr3: u64, pages: u64, hint: u64) callconv(.c) u64;
extern fn vmm_map_anon(cr3: u64, virt: u64, pages: u64, prot: u64) callconv(.c) c_int;
extern fn vmm_unmap(cr3: u64, virt: u64, pages: u64) callconv(.c) c_int;
extern fn vmm_protect(cr3: u64, virt: u64, pages: u64, prot: u64) callconv(.c) c_int;

extern fn qnu_user_range_ok(p: ?*const anyopaque, len: u64, need: u64) callconv(.c) bool;
extern fn app_layer_window_create(x: c_int, y: c_int, w: c_int, h: c_int, title: [*:0]const u8) callconv(.c) c_int;
extern fn app_layer_window_destroy(id: c_int) callconv(.c) c_int;
extern fn app_layer_window_present(id: c_int, buf: ?*const anyopaque, count: u64) callconv(.c) c_int;
extern fn app_layer_event_poll(id: c_int, out: ?*anyopaque, max: u64) callconv(.c) c_int;
extern fn app_layer_window_info(out_w: ?*u32, out_h: ?*u32, out_bpp: ?*u32) callconv(.c) c_int;

extern fn vfs_lookup(path: [*:0]const u8) callconv(.c) ?*VfsNode;
extern fn vfs_create(path: [*:0]const u8, node_type: u32) callconv(.c) ?*VfsNode;
extern fn vfs_node_get(n: ?*VfsNode) callconv(.c) void;
extern fn vfs_node_put(n: ?*VfsNode) callconv(.c) void;
extern fn vfs_read(n: ?*VfsNode, off: u64, buf: ?*anyopaque, len: u64) callconv(.c) c_int;
extern fn vfs_write(n: ?*VfsNode, off: u64, buf: ?*const anyopaque, len: u64) callconv(.c) c_int;
extern fn vfs_readdir(dir: ?*VfsNode, idx: u32, name: [*]u8, max: c_int, out_type: *u32) callconv(.c) c_int;

extern fn proc_current() callconv(.c) ?*Proc;
extern fn proc_check_signals(frame: ?*anyopaque) callconv(.c) void;
extern fn proc_rt_sigaction(sig: c_int, act: u64, old: u64, sigsetsize: u64) callconv(.c) c_int;
extern fn proc_rt_sigreturn() callconv(.c) c_int;
extern fn proc_fork() callconv(.c) c_int;
extern fn proc_exec(path: [*:0]const u8, argv: ?*const anyopaque, envp: ?*const anyopaque) callconv(.c) c_int;
extern fn proc_exit(code: c_int) callconv(.c) void;
extern fn proc_wait4(pid: c_int, status: ?*c_int, options: c_int) callconv(.c) i64;
extern fn proc_kill(pid: c_int, sig: c_int) callconv(.c) c_int;
extern fn proc_wake_futex(addr: u64) callconv(.c) c_int;

extern fn sched_current_rsp() callconv(.c) u64;
extern fn sched_request_switch() callconv(.c) void;
extern fn sched_yield() callconv(.c) void;
extern fn sched_sleep(ms: u64) callconv(.c) void;
extern fn sched_block_current(wake_tick: u64) callconv(.c) void;

inline fn rdmsr(msr: u32) u64 {
    var lo: u32 = undefined;
    var hi: u32 = undefined;
    asm volatile ("rdmsr"
        : [lo] "={eax}" (lo),
          [hi] "={edx}" (hi),
        : [msr] "{ecx}" (msr),
    );
    return (@as(u64, hi) << 32) | lo;
}

inline fn wrmsr(msr: u32, val: u64) void {
    const lo: u32 = @truncate(val);
    const hi: u32 = @truncate(val >> 32);
    asm volatile ("wrmsr"
        :
        : [lo] "{eax}" (lo),
          [hi] "{edx}" (hi),
          [msr] "{ecx}" (msr),
    );
}

inline fn qnuStac() void {}
inline fn qnuClac() void {}

inline fn userRangeOk(p: ?*const anyopaque, len: u64) bool {
    return qnu_user_range_ok(p, len, VM_READ);
}

inline fn userRangeWriteOk(p: ?*const anyopaque, len: u64) bool {
    return qnu_user_range_ok(p, len, VM_READ | VM_WRITE);
}

fn copyFromUser(dst: [*]u8, src: ?*const anyopaque, len: u64) c_int {
    if (!userRangeOk(src, len)) return -1;
    const s_ptr = src orelse return if (len == 0) 0 else -1;
    const s: [*]const u8 = @ptrCast(s_ptr);
    qnuStac();
    var i: u64 = 0;
    while (i < len) : (i += 1) {
        dst[i] = s[i];
    }
    qnuClac();
    return 0;
}

fn copyToUser(dst: ?*anyopaque, src: [*]const u8, len: u64) c_int {
    if (!userRangeWriteOk(dst, len)) return -1;
    const d_ptr = dst orelse return if (len == 0) 0 else -1;
    const d: [*]u8 = @ptrCast(d_ptr);
    qnuStac();
    var i: u64 = 0;
    while (i < len) : (i += 1) {
        d[i] = src[i];
    }
    qnuClac();
    return 0;
}

fn zeroBytes(dst: [*]u8, len: usize) void {
    var i: usize = 0;
    while (i < len) : (i += 1) {
        dst[i] = 0;
    }
}

fn writeUnaligned(comptime T: type, dst: [*]u8, val: T) void {
    const bytes: [@sizeOf(T)]u8 = @bitCast(val);
    inline for (0..@sizeOf(T)) |i| {
        dst[i] = bytes[i];
    }
}

pub export fn syscall_init() callconv(.c) void {
    wrmsr(MSR_STAR, (@as(u64, 0x08) << 32) | (@as(u64, 0x10) << 48));
    wrmsr(MSR_LSTAR, @intFromPtr(&syscall_entry));
    wrmsr(MSR_SFMASK, 0);
    var e = rdmsr(MSR_EFER);
    e |= 1 | (1 << 11); // SCE + NXE
    wrmsr(MSR_EFER, e);
    log_ok("Syscall interface initialized");
}

pub export fn syscall_set_kernel_rsp(rsp: u64) callconv(.c) void {
    _ = rsp;
}

fn fdRelease(p: *Proc, fd: c_int) void {
    if (fd < 0) return;
    const idx: usize = @intCast(fd);
    if (idx >= MAX_FD or !p.fds[idx].used) return;
    if (p.fds[idx].pipe) |pipe_ptr| {
        const pp: *Pipe = @ptrCast(@alignCast(pipe_ptr));
        if (p.fds[idx].fd_type == QNU_FD_PIPE_R) {
            pp.readers -= 1;
        } else if (p.fds[idx].fd_type == QNU_FD_PIPE_W) {
            pp.writers -= 1;
        }
        if (pp.readers <= 0 and pp.writers <= 0) {
            kfree(pipe_ptr);
        }
    }
    if (p.fds[idx].node) |nd| {
        vfs_node_put(nd);
    }
    p.fds[idx].used = false;
    p.fds[idx].node = null;
    p.fds[idx].pipe = null;
    p.fds[idx].off = 0;
}

fn fdAllocFile(p: *Proc, n: *VfsNode) c_int {
    var i: usize = 3;
    while (i < MAX_FD) : (i += 1) {
        if (!p.fds[i].used) {
            p.fds[i].used = true;
            p.fds[i].fd_type = QNU_FD_FILE;
            p.fds[i].node = n;
            p.fds[i].off = 0;
            p.fds[i].pipe = null;
            vfs_node_get(n);
            return @intCast(i);
        }
    }
    return -1;
}

fn fdAllocPipe(p: *Proc, pipe: *Pipe, fd_type: c_int) c_int {
    var i: usize = 3;
    while (i < MAX_FD) : (i += 1) {
        if (!p.fds[i].used) {
            p.fds[i].used = true;
            p.fds[i].fd_type = fd_type;
            p.fds[i].node = null;
            p.fds[i].off = 0;
            p.fds[i].pipe = @ptrCast(pipe);
            return @intCast(i);
        }
    }
    return -1;
}

fn fillStat(nd: ?*VfsNode, st: *QnuStat, cur: ?*Proc) void {
    zeroBytes(@ptrCast(st), @sizeOf(QnuStat));
    const node = nd orelse return;
    st.dev = 1;
    st.ino = @intFromPtr(node);
    st.nlink = 1;
    const mode: u32 = if (node.node_type == VFS_DIR)
        QNU_S_IFDIR
    else if ((node.flags & VFS_DEV) != 0)
        QNU_S_IFCHR
    else
        QNU_S_IFREG;
    st.mode = mode | 0o777;
    st.uid = if (cur) |c| c.uid else 0;
    st.gid = if (cur) |c| c.gid else 0;
    st.size = @intCast(node.size);
    st.blksize = 512;
    st.blocks = @intCast((node.size +% 511) / 512);
}

fn userPath(cur: ?*Proc, user_ptr: u64, out: [*]u8, max: usize) c_int {
    if (user_ptr == 0 or !userRangeOk(@ptrFromInt(user_ptr), 256)) return -14;
    const src: [*]const u8 = @ptrFromInt(user_ptr);
    qnuStac();
    var i: usize = 0;
    while (i + 1 < max and src[i] != 0) : (i += 1) {
        out[i] = src[i];
    }
    qnuClac();
    out[i] = 0;
    if (out[0] == '/') return 0;

    var tmp: [256]u8 = undefined;
    var j: usize = 0;
    if (cur) |c| {
        while (j < 200 and j < c.cwd.len and c.cwd[j] != 0) : (j += 1) {
            tmp[j] = c.cwd[j];
        }
    } else {
        tmp[0] = '/';
        j = 1;
    }
    if (j > 1 and tmp[j - 1] != '/') {
        tmp[j] = '/';
        j += 1;
    }
    var k: usize = 0;
    while (out[k] != 0 and j < 250) : (k += 1) {
        tmp[j] = out[k];
        j += 1;
    }
    tmp[j] = 0;

    i = 0;
    while (i < max and tmp[i] != 0) : (i += 1) {
        out[i] = tmp[i];
    }
    out[i] = 0;
    return 0;
}

fn clockNow(ts: *QnuTimespec) void {
    const t = pit_get_ticks();
    ts.tv_sec = rtc_unix_epoch();
    ts.tv_nsec = @as(i64, @intCast((t % 100) * 10000000));
}

fn fdReady(cur: *Proc, fd: c_int, write: bool) bool {
    if (fd == 1 or fd == 2) return write;
    if (fd < 0) return false;
    const idx: usize = @intCast(fd);
    if (idx >= MAX_FD or !cur.fds[idx].used) return false;
    if (cur.fds[idx].fd_type == QNU_FD_FILE) {
        const node = cur.fds[idx].node orelse return false;
        if (write) return true;
        return node.node_type == VFS_DIR or cur.fds[idx].off < node.size;
    }
    if (cur.fds[idx].fd_type == QNU_FD_PIPE_R) {
        const p_ptr = cur.fds[idx].pipe orelse return false;
        const p: *Pipe = @ptrCast(@alignCast(p_ptr));
        return !write and p.count > 0;
    }
    if (cur.fds[idx].fd_type == QNU_FD_PIPE_W) {
        const p_ptr = cur.fds[idx].pipe orelse return false;
        const p: *Pipe = @ptrCast(@alignCast(p_ptr));
        return write and p.count < PIPE_BUF;
    }
    return false;
}

fn logBuf(buf: [*]const u8, len: u64) void {
    var i: u64 = 0;
    while (i < len) : (i += 1) {
        var c: [2]u8 = .{ buf[i], 0 };
        log_write(@ptrCast(&c));
    }
}

fn copyStrFixed(dst: []u8, src: []const u8) void {
    for (dst) |*b| {
        b.* = 0;
    }
    const n = if (src.len < dst.len - 1) src.len else dst.len - 1;
    var i: usize = 0;
    while (i < n) : (i += 1) {
        dst[i] = src[i];
    }
}

pub export fn syscall_dispatch(n: u64, a1: u64, a2: u64, a3: u64, a4: u64, a5: u64) callconv(.c) i64 {
    const maybe_cur = proc_current();
    proc_check_signals(@ptrFromInt(sched_current_rsp()));

    switch (n) {
        0 => { // read
            const cur = maybe_cur orelse return -1;
            const fd = a1;
            const len = a3;
            const buf_opt: ?*anyopaque = @ptrFromInt(a2);
            if (len > 0 and !userRangeWriteOk(buf_opt, len)) return -14;
            if (fd >= MAX_FD or !cur.fds[fd].used) return -1;
            if (len == 0) return 0;
            const buf: [*]u8 = @ptrFromInt(a2);
            if (cur.fds[fd].fd_type == QNU_FD_FILE) {
                const node = cur.fds[fd].node;
                if (node) |nd| {
                    if ((nd.flags & VFS_DEV) != 0) {
                        const dr = devfs_read(&nd.name, nd.name.len, buf_opt, len, cur.fds[fd].off);
                        if (dr != -2) {
                            if (dr > 0) cur.fds[fd].off +%= @as(u64, @intCast(dr));
                            return dr;
                        }
                    }
                }
                const r = vfs_read(node, cur.fds[fd].off, buf_opt, len);
                if (r > 0) cur.fds[fd].off +%= @as(u64, @intCast(r));
                return r;
            }
            if (cur.fds[fd].fd_type == QNU_FD_PIPE_R) {
                const p_ptr = cur.fds[fd].pipe orelse return -1;
                const p: *Pipe = @ptrCast(@alignCast(p_ptr));
                var i: u64 = 0;
                while (i < len and p.count > 0) {
                    buf[i] = p.buf[p.r];
                    i += 1;
                    p.r = (p.r + 1) % @as(u32, PIPE_BUF);
                    p.count -= 1;
                }
                return @intCast(i);
            }
            return -1;
        },
        1 => { // write
            const fd = a1;
            const len = a3;
            const buf_opt: ?*const anyopaque = @ptrFromInt(a2);
            if (len > 0 and !userRangeOk(buf_opt, len)) return -14;
            if (fd == 1 or fd == 2) {
                if (len == 0) return 0;
                const buf: [*]const u8 = @ptrFromInt(a2);
                logBuf(buf, len);
                return @intCast(len);
            }
            const cur = maybe_cur orelse return -1;
            if (fd >= MAX_FD or !cur.fds[fd].used) return -1;
            if (len == 0) return 0;
            const buf: [*]const u8 = @ptrFromInt(a2);
            if (cur.fds[fd].fd_type == QNU_FD_FILE) {
                const node = cur.fds[fd].node;
                if (node) |nd| {
                    if ((nd.flags & VFS_DEV) != 0) {
                        const dw = devfs_write(&nd.name, nd.name.len, buf_opt, len, cur.fds[fd].off);
                        if (dw != -2) {
                            if (dw > 0) cur.fds[fd].off +%= @as(u64, @intCast(dw));
                            return dw;
                        }
                    }
                }
                return vfs_write(node, cur.fds[fd].off, buf_opt, len);
            }
            if (cur.fds[fd].fd_type == QNU_FD_PIPE_W) {
                const p_ptr = cur.fds[fd].pipe orelse return -1;
                const p: *Pipe = @ptrCast(@alignCast(p_ptr));
                var i: u64 = 0;
                while (i < len and p.count < PIPE_BUF) {
                    p.buf[p.w] = buf[i];
                    i += 1;
                    p.w = (p.w + 1) % @as(u32, PIPE_BUF);
                    p.count += 1;
                }
                return @intCast(i);
            }
            return -1;
        },
        2 => { // open
            const cur = maybe_cur orelse return -1;
            var path: [256]u8 = undefined;
            const pr = userPath(cur, a1, &path, path.len);
            if (pr != 0) return pr;
            const path_z: [*:0]const u8 = @ptrCast(&path);
            var node = vfs_lookup(path_z);
            if (node == null and (a2 & 64) != 0) {
                node = vfs_create(path_z, VFS_FILE);
            }
            const nd = node orelse return -1;
            // Device nodes are privileged: only uid 0 may open them.
            if ((nd.flags & VFS_DEV) != 0 and cur.uid != 0) return -13;
            return fdAllocFile(cur, nd);
        },
        3 => { // close
            const cur = maybe_cur orelse return 0;
            fdRelease(cur, @bitCast(@as(u32, @truncate(a1))));
            return 0;
        },
        4 => { // stat
            var path: [256]u8 = undefined;
            const pr = userPath(maybe_cur, a1, &path, path.len);
            if (pr != 0) return pr;
            const nd = vfs_lookup(@ptrCast(&path)) orelse return -2;
            var st: QnuStat = undefined;
            fillStat(nd, &st, maybe_cur);
            return if (copyToUser(@ptrFromInt(a2), @ptrCast(&st), @sizeOf(QnuStat)) != 0) -14 else 0;
        },
        5 => { // fstat
            const cur = maybe_cur orelse return -9;
            if (a1 >= MAX_FD or !cur.fds[a1].used) return -9;
            var st: QnuStat = undefined;
            const nd = cur.fds[a1].node orelse vfs_lookup("/");
            fillStat(nd, &st, cur);
            return if (copyToUser(@ptrFromInt(a2), @ptrCast(&st), @sizeOf(QnuStat)) != 0) -14 else 0;
        },
        7 => { // poll
            const cur = maybe_cur orelse return -1;
            const nfds = a2;
            const timeout: c_int = @bitCast(@as(u32, @truncate(a3)));
            if (nfds == 0) return 0;
            if (!userRangeWriteOk(@ptrFromInt(a1), nfds *% @sizeOf(QnuPollFd))) return -14;
            const fds: [*]QnuPollFd = @ptrFromInt(a1);
            var ready: c_int = 0;
            var pass: u64 = 0;
            while (pass < 2) : (pass += 1) {
                ready = 0;
                qnuStac();
                var i: u64 = 0;
                while (i < nfds) : (i += 1) {
                    const p = &fds[i];
                    p.revents = 0;
                    if (p.fd < 0) continue;
                    if ((p.events & 1) != 0 and fdReady(cur, p.fd, false)) p.revents |= 1;
                    if ((p.events & 4) != 0 and fdReady(cur, p.fd, true)) p.revents |= 4;
                    if (p.revents != 0) ready += 1;
                }
                qnuClac();
                if (ready != 0 or timeout <= 0 or pass == 1) break;
                sched_sleep(@intCast(timeout));
            }
            return ready;
        },
        8 => { // lseek
            const cur = maybe_cur orelse return -9;
            const fd: c_int = @bitCast(@as(u32, @truncate(a1)));
            if (fd < 0) return -9;
            const idx: usize = @intCast(fd);
            if (idx >= MAX_FD or !cur.fds[idx].used) return -9;
            const off: i64 = @bitCast(a2);
            var base: u64 = 0;
            if (a3 == 1) {
                base = cur.fds[idx].off;
            } else if (a3 == 2) {
                base = if (cur.fds[idx].node) |nd| nd.size else 0;
            } else if (a3 != 0) {
                return -22;
            }
            const next: i64 = @as(i64, @bitCast(base)) +% off;
            if (next < 0) return -22;
            cur.fds[idx].off = @bitCast(next);
            return next;
        },
        9 => { // mmap (anonymous or file-backed copy)
            const cur = maybe_cur orelse return -12;
            const addr = a1;
            const len = a2;
            const prot = a3 & 7;
            const flags = a4;
            if (len == 0 or (len & 0xFFF) != 0) return -22;
            const pages = len / 4096;
            const fixed = (flags & 0x10) != 0;
            const anon = (flags & 0x20) != 0 or @as(i64, @bitCast(a5)) == -1;
            const base = if (fixed) addr else if (addr != 0) addr else vmm_find_free(cur.cr3, pages, 0);
            if (base == 0 or base >= USER_LIMIT) return -12;
            if (vmm_map_anon(cur.cr3, base, pages, prot) != 0) return -12;
            if (!anon and a5 < MAX_FD and cur.fds[a5].used) {
                if (cur.fds[a5].node) |nd| {
                    if (nd.data) |src_data| {
                        const copy_len = if (len < nd.size) len else nd.size;
                        const dst: [*]u8 = @ptrFromInt(base);
                        var i: u64 = 0;
                        while (i < copy_len) : (i += 1) {
                            dst[i] = src_data[i];
                        }
                    }
                }
            }
            return @bitCast(base);
        },
        10 => { // mprotect
            const cur = maybe_cur orelse return -1;
            const len = a2;
            if (len == 0 or (len & 0xFFF) != 0) return -22;
            return vmm_protect(cur.cr3, a1, len / 4096, a3 & 7);
        },
        11 => { // munmap
            const cur = maybe_cur orelse return -1;
            const len = a2;
            if (len == 0 or (len & 0xFFF) != 0) return -22;
            return vmm_unmap(cur.cr3, a1, len / 4096);
        },
        12 => { // brk
            const cur = maybe_cur orelse return -1;
            if (cur.pid <= 0) return -1;
            const old = cur.brk;
            if (a1 == 0) return @bitCast(old);
            const newbrk = a1;
            if (newbrk < cur.brk_base) return @bitCast(old);
            const hhdm = boot_info_get().hhdm_offset;
            const old_top = (old +% 0xFFF) & ~@as(u64, 0xFFF);
            const new_top = (newbrk +% 0xFFF) & ~@as(u64, 0xFFF);
            if (new_top > old_top) {
                var va = old_top;
                while (va < new_top) : (va +%= 0x1000) {
                    const pg = pmm_alloc_page() orelse return @bitCast(cur.brk);
                    vmm_map_to(
                        @ptrFromInt(cur.cr3 +% hhdm),
                        va,
                        @intFromPtr(pg) -% hhdm,
                        vmm_pte_flags(VM_READ | VM_WRITE | VM_USER),
                    );
                }
            } else if (new_top < old_top) {
                _ = vmm_unmap(cur.cr3, new_top, (old_top - new_top) / 0x1000);
            }
            cur.brk = newbrk;
            return @bitCast(newbrk);
        },
        13 => return proc_rt_sigaction(@bitCast(@as(u32, @truncate(a1))), a2, a3, a4),
        14 => { // rt_sigprocmask
            const cur = maybe_cur orelse return -1;
            const old = cur.sigmask;
            if (a3 != 0 and copyToUser(@ptrFromInt(a3), @ptrCast(&old), @sizeOf(u64)) != 0) return -14;
            if (a2 != 0) {
                var set: u64 = 0;
                if (copyFromUser(@ptrCast(&set), @ptrFromInt(a2), @sizeOf(u64)) != 0) return -14;
                if (a1 == 0) {
                    cur.sigmask |= set;
                } else if (a1 == 1) {
                    cur.sigmask &= ~set;
                } else if (a1 == 2) {
                    cur.sigmask = set;
                } else {
                    return -22;
                }
            }
            return 0;
        },
        15 => return proc_rt_sigreturn(),
        16 => { // ioctl
            const cur = maybe_cur orelse return -9;
            const fd: c_int = @bitCast(@as(u32, @truncate(a1)));
            if (fd < 0) return -9;
            const idx: usize = @intCast(fd);
            if (idx >= MAX_FD or !cur.fds[idx].used) return -9;
            const req = a2;
            if (req == 0x5413) { // TIOCGWINSZ
                var w = QnuWinsize{ .row = 24, .col = 80, .xp = 0, .yp = 0 };
                if (copyToUser(@ptrFromInt(a3), @ptrCast(&w), @sizeOf(QnuWinsize)) != 0) return -14;
                return 0;
            }
            if (req == 0x541B) { // FIONREAD
                var count: u32 = 0;
                if (cur.fds[idx].fd_type == QNU_FD_FILE) {
                    if (cur.fds[idx].node) |nd| {
                        count = if (nd.size > cur.fds[idx].off)
                            @truncate(nd.size - cur.fds[idx].off)
                        else
                            0;
                    }
                } else if (cur.fds[idx].fd_type == QNU_FD_PIPE_R) {
                    if (cur.fds[idx].pipe) |p_ptr| {
                        const p: *Pipe = @ptrCast(@alignCast(p_ptr));
                        count = p.count;
                    }
                }
                if (copyToUser(@ptrFromInt(a3), @ptrCast(&count), @sizeOf(u32)) != 0) return -14;
                return 0;
            }
            return -25; // ENOTTY
        },
        22 => { // pipe
            const cur = maybe_cur orelse return -1;
            if (!userRangeOk(@ptrFromInt(a1), @sizeOf(c_int) * 2)) return -14;
            const raw = kmalloc(@sizeOf(Pipe)) orelse return -12;
            const p: *Pipe = @ptrCast(@alignCast(raw));
            p.r = 0;
            p.w = 0;
            p.count = 0;
            p.readers = 1;
            p.writers = 1;
            const r = fdAllocPipe(cur, p, QNU_FD_PIPE_R);
            const w = fdAllocPipe(cur, p, QNU_FD_PIPE_W);
            if (r < 0 or w < 0) {
                if (r >= 0) cur.fds[@intCast(r)].used = false;
                if (w >= 0) cur.fds[@intCast(w)].used = false;
                kfree(raw);
                return -1;
            }
            const pfd: [*]c_int = @ptrFromInt(a1);
            pfd[0] = r;
            pfd[1] = w;
            return 0;
        },
        23 => { // select
            const cur = maybe_cur orelse return -1;
            const nfds: c_int = @bitCast(@as(u32, @truncate(a1)));
            if (nfds < 0 or nfds > 1024) return -22;
            const rf: ?[*]u64 = if (a2 != 0) @ptrFromInt(a2) else null;
            const wf: ?[*]u64 = if (a3 != 0) @ptrFromInt(a3) else null;
            const ef: ?[*]u64 = if (a4 != 0) @ptrFromInt(a4) else null;
            if (rf != null and !userRangeWriteOk(@ptrFromInt(a2), 128)) return -14;
            if (wf != null and !userRangeWriteOk(@ptrFromInt(a3), 128)) return -14;
            if (ef != null and !userRangeWriteOk(@ptrFromInt(a4), 128)) return -14;
            var ready: c_int = 0;
            qnuStac();
            var fd: c_int = 0;
            while (fd < nfds) : (fd += 1) {
                const ufd: usize = @intCast(fd);
                const word = ufd / 64;
                const bit = @as(u64, 1) << @intCast(ufd % 64);
                if (rf) |rset| {
                    if ((rset[word] & bit) != 0) {
                        if (fdReady(cur, fd, false)) {
                            ready += 1;
                        } else {
                            rset[word] &= ~bit;
                        }
                    }
                }
                if (wf) |wset| {
                    if ((wset[word] & bit) != 0) {
                        if (fdReady(cur, fd, true)) {
                            ready += 1;
                        } else {
                            wset[word] &= ~bit;
                        }
                    }
                }
                if (ef) |eset| {
                    eset[word] &= ~bit;
                }
            }
            qnuClac();
            if (ready == 0 and a5 != 0) {
                var tv: QnuTimeval = undefined;
                if (copyFromUser(@ptrCast(&tv), @ptrFromInt(a5), @sizeOf(QnuTimeval)) == 0) {
                    const ms: u64 = @as(u64, @bitCast(tv.tv_sec)) *% 1000 +% @as(u64, @bitCast(tv.tv_usec)) / 1000;
                    if (ms > 0) sched_sleep(ms);
                }
            }
            return ready;
        },
        24 => { // sched_yield
            sched_yield();
            return 0;
        },
        32 => { // dup
            const cur = maybe_cur orelse return -1;
            const old: c_int = @bitCast(@as(u32, @truncate(a1)));
            if (old < 0) return -1;
            const old_idx: usize = @intCast(old);
            if (old_idx >= MAX_FD or !cur.fds[old_idx].used) return -1;
            var i: usize = 3;
            while (i < MAX_FD) : (i += 1) {
                if (!cur.fds[i].used) {
                    cur.fds[i] = cur.fds[old_idx];
                    return @intCast(i);
                }
            }
            return -1;
        },
        33 => { // dup2
            const cur = maybe_cur orelse return -1;
            const old: c_int = @bitCast(@as(u32, @truncate(a1)));
            const neu: c_int = @bitCast(@as(u32, @truncate(a2)));
            if (old < 0 or neu < 0) return -1;
            const old_idx: usize = @intCast(old);
            const neu_idx: usize = @intCast(neu);
            if (old_idx >= MAX_FD or !cur.fds[old_idx].used or neu_idx >= MAX_FD) return -1;
            if (old == neu) return neu;
            cur.fds[neu_idx] = cur.fds[old_idx];
            return neu;
        },
        35 => { // nanosleep
            var ts: QnuTimespec = undefined;
            if (copyFromUser(@ptrCast(&ts), @ptrFromInt(a1), @sizeOf(QnuTimespec)) != 0) return -14;
            if (ts.tv_sec < 0 or ts.tv_nsec < 0) return -22;
            const ms: u64 = @as(u64, @intCast(ts.tv_sec)) *% 1000 +% @as(u64, @intCast(ts.tv_nsec)) / 1000000;
            if (ms > 0) sched_sleep(ms);
            return 0;
        },
        39 => return if (maybe_cur) |c| c.pid else 1, // getpid
        41 => { // socket
            return qnu_socket(@bitCast(@as(u32, @truncate(a1))), @bitCast(@as(u32, @truncate(a2))), @bitCast(@as(u32, @truncate(a3))));
        },
        42 => { // connect
            return qnu_connect(@bitCast(@as(u32, @truncate(a1))), @truncate(a2), @truncate(a3));
        },
        44 => { // sendto
            if (a3 > 0 and !userRangeOk(@ptrFromInt(a2), a3)) return -14;
            return qnu_sendto(@bitCast(@as(u32, @truncate(a1))), @ptrFromInt(a2), @truncate(a3), @truncate(a4), @truncate(a5));
        },
        45 => { // recvfrom
            if (a3 > 0 and !userRangeWriteOk(@ptrFromInt(a2), a3)) return -14;
            return qnu_recvfrom(@bitCast(@as(u32, @truncate(a1))), @ptrFromInt(a2), @truncate(a3), null, null);
        },
        49 => { // bind
            return qnu_bind(@bitCast(@as(u32, @truncate(a1))), @truncate(a2), @truncate(a3));
        },
        43, 46, 47, 48, 50, 51, 52 => return -97, // EAFNOSUPPORT
        53 => { // socketpair(AF_UNIX, SOCK_STREAM) -> pipe pair
            const cur = maybe_cur orelse return -1;
            if (a1 != 1 or a2 != 1) return -97;
            if (!userRangeWriteOk(@ptrFromInt(a3), @sizeOf(c_int) * 2)) return -14;
            const raw = kmalloc(@sizeOf(Pipe)) orelse return -12;
            const p: *Pipe = @ptrCast(@alignCast(raw));
            p.r = 0;
            p.w = 0;
            p.count = 0;
            p.readers = 1;
            p.writers = 1;
            const r = fdAllocPipe(cur, p, QNU_FD_PIPE_R);
            const w = fdAllocPipe(cur, p, QNU_FD_PIPE_W);
            if (r < 0 or w < 0) {
                if (r >= 0) cur.fds[@intCast(r)].used = false;
                if (w >= 0) cur.fds[@intCast(w)].used = false;
                kfree(raw);
                return -1;
            }
            const pfd: [*]c_int = @ptrFromInt(a3);
            qnuStac();
            pfd[0] = r;
            pfd[1] = w;
            qnuClac();
            return 0;
        },
        57 => { // fork
            const cur = maybe_cur orelse return -38;
            if (cur.pid <= 0) return -38;
            return proc_fork();
        },
        59 => { // execve
            var path: [256]u8 = undefined;
            const pr = userPath(maybe_cur, a1, &path, path.len);
            if (pr != 0) return pr;
            if (a2 != 0 and !userRangeOk(@ptrFromInt(a2), @sizeOf(u64))) return -14;
            if (a3 != 0 and !userRangeOk(@ptrFromInt(a3), @sizeOf(u64))) return -14;
            return proc_exec(@ptrCast(&path), @ptrFromInt(a2), @ptrFromInt(a3));
        },
        60 => { // exit
            proc_exit(@bitCast(@as(u32, @truncate(a1))));
            sched_request_switch();
            return 0;
        },
        61 => return proc_wait4(@bitCast(@as(u32, @truncate(a1))), @ptrFromInt(a2), @bitCast(@as(u32, @truncate(a3)))),
        62 => return proc_kill(@bitCast(@as(u32, @truncate(a1))), @bitCast(@as(u32, @truncate(a2)))),
        63 => { // uname
            if (!userRangeOk(@ptrFromInt(a1), @sizeOf(QnuUtsname))) return -14;
            const u: *QnuUtsname = @ptrFromInt(a1);
            copyStrFixed(&u.sysname, "QNU");
            copyStrFixed(&u.nodename, "qnu");
            copyStrFixed(&u.release, "0.1");
            copyStrFixed(&u.version, "QNU 0.1");
            copyStrFixed(&u.machine, "x86_64");
            return 0;
        },
        79 => { // getcwd
            const cur = maybe_cur orelse return -1;
            const len = a2;
            if (len > 0 and !userRangeWriteOk(@ptrFromInt(a1), len)) return -14;
            const buf: [*]u8 = @ptrFromInt(a1);
            var i: usize = 0;
            while (i < cur.cwd.len and cur.cwd[i] != 0 and @as(u64, i) + 1 < len) : (i += 1) {
                buf[i] = cur.cwd[i];
            }
            if (len > 0) buf[i] = 0;
            return @intCast(i);
        },
        80 => { // chdir
            const cur = maybe_cur orelse return -1;
            if (!userRangeOk(@ptrFromInt(a1), 1)) return -14;
            const p: [*:0]const u8 = @ptrFromInt(a1);
            const node = vfs_lookup(p) orelse return -1;
            if (node.node_type != VFS_DIR) return -1;
            var i: usize = 0;
            while (i < 127 and p[i] != 0) : (i += 1) {
                cur.cwd[i] = p[i];
            }
            cur.cwd[i] = 0;
            return 0;
        },
        95 => { // umask
            const old: u32 = if (maybe_cur) |c| c.umask else 0o22;
            if (maybe_cur) |c| c.umask = @truncate(a1 & 0o777);
            return @intCast(old);
        },
        99 => { // sysinfo
            const info: ?*QnuSysinfo = @ptrFromInt(a1);
            if (!userRangeWriteOk(info, @sizeOf(QnuSysinfo))) return -14;
            return qnu_sysinfo(info);
        },
        102 => return if (maybe_cur) |c| c.uid else 0, // getuid
        104 => return if (maybe_cur) |c| c.gid else 0, // getgid
        105 => { // setuid
            if (maybe_cur) |c| c.uid = @truncate(a1);
            return 0;
        },
        107 => return if (maybe_cur) |c| c.uid else 0, // geteuid
        108 => return if (maybe_cur) |c| c.gid else 0, // getegid
        110 => return if (maybe_cur) |c| c.ppid else 0, // getppid
        127 => { // rt_sigpending
            const pending: u64 = if (maybe_cur) |c| (@as(u64, c.pending_sigs) & ~c.sigmask) else 0;
            return if (copyToUser(@ptrFromInt(a1), @ptrCast(&pending), @sizeOf(u64)) != 0) -14 else 0;
        },
        157 => { // prctl - PR_SET_NAME
            const cur = maybe_cur orelse return -22;
            if (a1 == 15) {
                if (!userRangeOk(@ptrFromInt(a2), 16)) return -14;
                const src: [*]const u8 = @ptrFromInt(a2);
                qnuStac();
                var i: usize = 0;
                while (i < 31 and src[i] != 0) : (i += 1) {
                    cur.name[i] = src[i];
                }
                cur.name[i] = 0;
                qnuClac();
                return 0;
            }
            return -22;
        },
        158 => { // arch_prctl
            const code = a1;
            if (code == 0x1002) {
                wrmsr(MSR_FS_BASE, a2);
                if (maybe_cur) |c| c.fs_base = a2;
                return 0;
            }
            if (code == 0x1003) {
                const v = rdmsr(MSR_FS_BASE);
                return if (copyToUser(@ptrFromInt(a2), @ptrCast(&v), 8) != 0) -14 else 0;
            }
            if (code == 0x1001) {
                wrmsr(MSR_GS_BASE, a2);
                if (maybe_cur) |c| c.gs_base = a2;
                return 0;
            }
            if (code == 0x1004) {
                const v = rdmsr(MSR_GS_BASE);
                return if (copyToUser(@ptrFromInt(a2), @ptrCast(&v), 8) != 0) -14 else 0;
            }
            return -22;
        },
        186 => return if (maybe_cur) |c| c.pid else 1, // gettid
        202 => { // futex (WAIT/WAKE)
            const addr = a1;
            if (!userRangeOk(@ptrFromInt(addr), @sizeOf(u32))) return -14;
            if (a2 == 1) return proc_wake_futex(addr); // FUTEX_WAKE
            if (a2 == 0) { // FUTEX_WAIT
                const ptr: *const u32 = @ptrFromInt(addr);
                qnuStac();
                const observed = ptr.*;
                qnuClac();
                if (observed != @as(u32, @truncate(a3))) return -11; // EAGAIN
                if (maybe_cur) |c| {
                    c.futex_addr = addr;
                    sched_block_current(0);
                }
                return 0;
            }
            return -22;
        },
        217 => { // getdents64
            const cur = maybe_cur orelse return -1;
            const fd: c_int = @bitCast(@as(u32, @truncate(a1)));
            if (a3 > 0 and !userRangeOk(@ptrFromInt(a2), a3)) return -14;
            if (fd < 0) return -1;
            const fidx: usize = @intCast(fd);
            if (fidx >= MAX_FD or !cur.fds[fidx].used or cur.fds[fidx].fd_type != QNU_FD_FILE) return -1;
            const dir = cur.fds[fidx].node orelse return -1;
            if (dir.node_type != VFS_DIR) return -1;

            var name: [64]u8 = undefined;
            var dtype: u32 = 0;
            const idx: u32 = @truncate(cur.fds[fidx].off);
            const r = vfs_readdir(dir, idx, &name, 64, &dtype);
            if (r <= 0) return 0;

            var namelen: usize = 0;
            while (namelen < name.len and name[namelen] != 0) : (namelen += 1) {}
            var reclen: usize = 8 + 8 + 2 + 1 + namelen + 1;
            reclen = (reclen + 7) & ~@as(usize, 7);
            if (reclen > a3) return -1;

            const dent: [*]u8 = @ptrFromInt(a2);
            const d_ino: u64 = idx + 1;
            const d_off: i64 = @intCast(idx + 1);
            const d_reclen: u16 = @intCast(reclen);
            const d_type: u8 = if (dtype == VFS_DIR) 4 else 8;
            writeUnaligned(u64, dent + 0, d_ino);
            writeUnaligned(i64, dent + 8, d_off);
            writeUnaligned(u16, dent + 16, d_reclen);
            dent[18] = d_type;
            var i: usize = 0;
            while (i <= namelen) : (i += 1) {
                dent[19 + i] = name[i];
            }
            cur.fds[fidx].off +%= 1;
            return @intCast(reclen);
        },
        218 => { // set_tid_address
            if (maybe_cur) |c| c.clear_child_tid = a1;
            return if (maybe_cur) |c| c.pid else 1;
        },
        228 => { // clock_gettime
            var ts: QnuTimespec = undefined;
            clockNow(&ts);
            return if (copyToUser(@ptrFromInt(a2), @ptrCast(&ts), @sizeOf(QnuTimespec)) != 0) -14 else 0;
        },
        231 => { // exit_group
            proc_exit(@bitCast(@as(u32, @truncate(a1))));
            sched_request_switch();
            return 0;
        },
        262 => { // newfstatat
            var path: [256]u8 = undefined;
            if (a2 != 0) {
                const pr = userPath(maybe_cur, a2, &path, path.len);
                if (pr != 0) return pr;
            } else {
                path[0] = 0;
            }
            var nd: ?*VfsNode = if (path[0] != 0) vfs_lookup(@ptrCast(&path)) else null;
            if (nd == null and (a4 & 0x1000) != 0 and a1 < MAX_FD) {
                if (maybe_cur) |c| {
                    nd = c.fds[a1].node; // AT_EMPTY_PATH
                }
            }
            const node = nd orelse return -2;
            var st: QnuStat = undefined;
            fillStat(node, &st, maybe_cur);
            return if (copyToUser(@ptrFromInt(a3), @ptrCast(&st), @sizeOf(QnuStat)) != 0) -14 else 0;
        },
        318 => { // getrandom
            const len = a2;
            if (len == 0) return 0;
            if (!userRangeWriteOk(@ptrFromInt(a1), len)) return -14;
            qnuStac();
            const n_bytes = random_bytes(@ptrFromInt(a1), @intCast(len));
            qnuClac();
            return @intCast(n_bytes);
        },
        // ---- Native QNU application layer ABI (Qt QPA / KWin backend) ----
        500 => { // qnu_window_create(x, y, w, h, title)
            var title: [64]u8 = undefined;
            if (userPath(maybe_cur, a5, &title, title.len) != 0) return -14;
            return app_layer_window_create(@bitCast(@as(u32, @truncate(a1))),
                @bitCast(@as(u32, @truncate(a2))),
                @bitCast(@as(u32, @truncate(a3))),
                @bitCast(@as(u32, @truncate(a4))), @ptrCast(&title));
        },
        501 => { // qnu_window_destroy(id)
            return app_layer_window_destroy(@bitCast(@as(u32, @truncate(a1))));
        },
        502 => { // qnu_window_present(id, argb_buf, pixel_count)
            const count = a3;
            if (!userRangeWriteOk(@ptrFromInt(a2), count * 4)) return -14;
            return app_layer_window_present(@bitCast(@as(u32, @truncate(a1))),
                @ptrFromInt(a2), count);
        },
        503 => { // qnu_event_poll(id, out_events, max_events)
            const max = a3;
            if (max == 0 or max > 64) return -22;
            if (!userRangeWriteOk(@ptrFromInt(a2), max * 20)) return -14;
            return app_layer_event_poll(@bitCast(@as(u32, @truncate(a1))),
                @ptrFromInt(a2), max);
        },
        504 => { // qnu_display_info(out_w, out_h, out_bpp)
            const pw: ?*u32 = if (a1 != 0) @ptrFromInt(a1) else null;
            const ph: ?*u32 = if (a2 != 0) @ptrFromInt(a2) else null;
            const pb: ?*u32 = if (a3 != 0) @ptrFromInt(a3) else null;
            if (pw != null and !userRangeWriteOk(pw, 4)) return -14;
            if (ph != null and !userRangeWriteOk(ph, 4)) return -14;
            if (pb != null and !userRangeWriteOk(pb, 4)) return -14;
            return app_layer_window_info(pw, ph, pb);
        },
        else => return -38, // -ENOSYS
    }
}
