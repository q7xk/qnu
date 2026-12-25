// kernel/mm/pmm.zig: physical page bitmap allocator in Zig (pmm_init, pmm_alloc_page, pmm_free_page).
const PAGE_SIZE: u64 = 4096;
const LIMINE_MEMMAP_USABLE: u64 = 0;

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

const LimineMemmapEntry = extern struct {
    base: u64,
    length: u64,
    entry_type: u64,
};

const LimineMemmapResponse = extern struct {
    revision: u64,
    entry_count: u64,
    entries: [*]*LimineMemmapEntry,
};

const Spinlock = extern struct {
    locked: u32 = 0,

    fn init(self: *Spinlock) void {
        self.locked = 0;
    }

    fn lock(self: *Spinlock) void {
        while (@atomicRmw(u32, &self.locked, .Xchg, 1, .acquire) != 0) {
            while (@atomicLoad(u32, &self.locked, .monotonic) != 0) {
                asm volatile ("pause");
            }
        }
    }

    fn unlock(self: *Spinlock) void {
        @atomicStore(u32, &self.locked, 0, .release);
    }
};

extern fn boot_info_get() callconv(.c) *const QnuBootInfo;
extern fn boot_memmap() callconv(.c) ?*LimineMemmapResponse;
extern fn log_write(s: [*:0]const u8) callconv(.c) void;
extern fn panic(msg: [*:0]const u8) callconv(.c) noreturn;

var bitmap: ?[*]u8 = null;
var bitmap_size: u64 = 0;
var total_pages: u64 = 0;
var free_pages_count: u64 = 0;
var hhdm: u64 = 0;
var pmm_lock: Spinlock = .{};

inline fn bmSet(i: u64) void {
    const bm = bitmap orelse return;
    bm[i / 8] |= @as(u8, 1) << @intCast(i % 8);
}

inline fn bmClear(i: u64) void {
    const bm = bitmap orelse return;
    bm[i / 8] &= ~(@as(u8, 1) << @intCast(i % 8));
}

inline fn bmTest(i: u64) bool {
    const bm = bitmap orelse return true;
    return (bm[i / 8] & (@as(u8, 1) << @intCast(i % 8))) != 0;
}

fn zeroBytes(addr: [*]u8, len: u64) void {
    var i: u64 = 0;
    while (i < len) : (i += 1) {
        addr[i] = 0;
    }
}

fn logPmmReady(pages: u64) void {
    const prefix = "[OK] PMM initialized (";
    const suffix = " free pages)\n";
    var buf: [96]u8 = undefined;
    var pos: usize = 0;

    for (prefix) |c| {
        buf[pos] = c;
        pos += 1;
    }

    var digits: [24]u8 = undefined;
    var dlen: usize = 0;
    var n = pages;
    if (n == 0) {
        digits[0] = '0';
        dlen = 1;
    } else {
        while (n > 0) : (n /= 10) {
            digits[dlen] = @intCast('0' + (n % 10));
            dlen += 1;
        }
    }
    while (dlen > 0) {
        dlen -= 1;
        buf[pos] = digits[dlen];
        pos += 1;
    }

    for (suffix) |c| {
        buf[pos] = c;
        pos += 1;
    }
    buf[pos] = 0;
    log_write(@ptrCast(&buf));
}

pub export fn pmm_init() callconv(.c) void {
    pmm_lock.init();
    hhdm = boot_info_get().hhdm_offset;
    const mm = boot_memmap() orelse panic("No memmap");

    var highest: u64 = 0;
    var i: u64 = 0;
    while (i < mm.entry_count) : (i += 1) {
        const e = mm.entries[i];
        const top = e.base +% e.length;
        if (top > highest) highest = top;
    }
    total_pages = highest / PAGE_SIZE;
    bitmap_size = (total_pages + 7) / 8;

    // Find a place for bitmap in usable memory.
    bitmap = null;
    i = 0;
    while (i < mm.entry_count) : (i += 1) {
        const e = mm.entries[i];
        if (e.entry_type == LIMINE_MEMMAP_USABLE and e.length >= bitmap_size) {
            bitmap = @ptrFromInt(e.base +% hhdm);
            break;
        }
    }
    const bm = bitmap orelse panic("No space for PMM bitmap");

    // Mark all pages used.
    i = 0;
    while (i < bitmap_size) : (i += 1) {
        bm[i] = 0xFF;
    }
    free_pages_count = 0;

    // Free usable regions.
    i = 0;
    while (i < mm.entry_count) : (i += 1) {
        const e = mm.entries[i];
        if (e.entry_type != LIMINE_MEMMAP_USABLE) continue;
        const base = (e.base +% (PAGE_SIZE - 1)) / PAGE_SIZE;
        const end = (e.base +% e.length) / PAGE_SIZE;
        var p = base;
        while (p < end and p < total_pages) : (p += 1) {
            if (bmTest(p)) {
                bmClear(p);
                free_pages_count += 1;
            }
        }
    }

    // Reserve bitmap pages.
    const bmp_phys = @intFromPtr(bm) -% hhdm;
    const bmp_start = bmp_phys / PAGE_SIZE;
    const bmp_pages = (bitmap_size + PAGE_SIZE - 1) / PAGE_SIZE;
    var p = bmp_start;
    while (p < bmp_start + bmp_pages and p < total_pages) : (p += 1) {
        if (!bmTest(p)) {
            bmSet(p);
            free_pages_count -= 1;
        }
    }

    logPmmReady(free_pages_count);
}

pub export fn pmm_alloc_page() callconv(.c) ?*anyopaque {
    var addr: ?*anyopaque = null;
    pmm_lock.lock();
    var i: u64 = 0;
    while (i < total_pages) : (i += 1) {
        if (!bmTest(i)) {
            bmSet(i);
            if (free_pages_count > 0) free_pages_count -= 1;
            const raw: [*]u8 = @ptrFromInt(i * PAGE_SIZE +% hhdm);
            zeroBytes(raw, PAGE_SIZE);
            addr = @ptrCast(raw);
            break;
        }
    }
    pmm_lock.unlock();
    return addr;
}

pub export fn pmm_free_page(page: ?*anyopaque) callconv(.c) void {
    const p = page orelse return;
    const phys = @intFromPtr(p) -% hhdm;
    const i = phys / PAGE_SIZE;
    pmm_lock.lock();
    if (i < total_pages and bmTest(i)) {
        bmClear(i);
        free_pages_count += 1;
    }
    pmm_lock.unlock();
}

pub export fn pmm_free_pages() callconv(.c) u64 {
    pmm_lock.lock();
    const n = free_pages_count;
    pmm_lock.unlock();
    return n;
}

pub export fn pmm_alloc_pages(count: u64) callconv(.c) ?*anyopaque {
    if (count == 0) return null;
    var addr: ?*anyopaque = null;
    pmm_lock.lock();
    var run: u64 = 0;
    var start: u64 = 0;
    var i: u64 = 0;
    while (i < total_pages) : (i += 1) {
        if (!bmTest(i)) {
            if (run == 0) start = i;
            run += 1;
            if (run >= count) {
                var j = start;
                while (j < start + count) : (j += 1) {
                    bmSet(j);
                    if (free_pages_count > 0) free_pages_count -= 1;
                }
                const raw: [*]u8 = @ptrFromInt(start * PAGE_SIZE +% hhdm);
                zeroBytes(raw, count * PAGE_SIZE);
                addr = @ptrCast(raw);
                break;
            }
        } else {
            run = 0;
        }
    }
    pmm_lock.unlock();
    return addr;
}
