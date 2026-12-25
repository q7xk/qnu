// kernel/mm/heap.zig: kernel heap free-list allocator in Zig (heap_init, kmalloc, kfree).
const HEAP_START: u64 = 0xFFFF900000000000;
const PAGE_SIZE: usize = 4096;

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

const Block = extern struct {
    size: usize,
    free: bool,
    next: ?*Block,
};

extern fn boot_info_get() callconv(.c) *const QnuBootInfo;
extern fn pmm_alloc_page() callconv(.c) ?*anyopaque;
extern fn vmm_map(virt: u64, phys: u64, flags: u64) callconv(.c) void;
extern fn log_ok(msg: [*:0]const u8) callconv(.c) void;
extern fn panic(msg: [*:0]const u8) callconv(.c) noreturn;

var head: ?*Block = null;
var heap_end: u64 = 0;
var hhdm_off: u64 = 0;
var heap_lock: Spinlock = .{};

// Called with heap_lock held.
fn heapGrow(needed: usize) void {
    const pages = (needed + @sizeOf(Block) + PAGE_SIZE - 1) / PAGE_SIZE;
    var i: usize = 0;
    while (i < pages) : (i += 1) {
        const p = pmm_alloc_page() orelse panic("Heap OOM");
        const phys = @intFromPtr(p) -% hhdm_off;
        vmm_map(heap_end, phys, 0x3);
        heap_end +%= PAGE_SIZE;
    }
}

pub export fn heap_init() callconv(.c) void {
    hhdm_off = boot_info_get().hhdm_offset;
    heap_end = HEAP_START;
    heap_lock.init();
    heapGrow(1024 * 1024);
    const h: *Block = @ptrFromInt(HEAP_START);
    h.size = @as(usize, @intCast(heap_end -% HEAP_START)) - @sizeOf(Block);
    h.free = true;
    h.next = null;
    head = h;
    log_ok("Heap initialized (free-list)");
}

pub export fn kmalloc(req_size: usize) callconv(.c) ?*anyopaque {
    if (req_size == 0) return null;
    const size = (req_size +% 15) & ~@as(usize, 15);
    var result: ?*anyopaque = null;

    heap_lock.lock();
    var maybe_cur = head;
    while (maybe_cur) |cur| {
        if (cur.free and cur.size >= size) {
            if (cur.size >= size + @sizeOf(Block) + 16) {
                const cur_bytes: [*]u8 = @ptrCast(cur);
                const next_block: *Block = @ptrCast(@alignCast(cur_bytes + @sizeOf(Block) + size));
                next_block.size = cur.size - size - @sizeOf(Block);
                next_block.free = true;
                next_block.next = cur.next;
                cur.next = next_block;
                cur.size = size;
            }
            cur.free = false;
            const cur_bytes: [*]u8 = @ptrCast(cur);
            result = @ptrCast(cur_bytes + @sizeOf(Block));
            break;
        }
        if (cur.next == null) {
            const old_end = heap_end;
            heapGrow(size + @sizeOf(Block));
            const grown: usize = @intCast(heap_end -% old_end);
            if (cur.free) {
                cur.size += grown;
            } else {
                const new_block: *Block = @ptrFromInt(old_end);
                new_block.size = grown - @sizeOf(Block);
                new_block.free = true;
                new_block.next = null;
                cur.next = new_block;
            }
            continue;
        }
        maybe_cur = cur.next;
    }
    heap_lock.unlock();
    return result;
}

pub export fn kfree(ptr: ?*anyopaque) callconv(.c) void {
    const p = ptr orelse return;
    heap_lock.lock();
    const byte_ptr: [*]u8 = @ptrCast(p);
    const b: *Block = @ptrCast(@alignCast(byte_ptr - @sizeOf(Block)));
    b.free = true;

    var maybe_cur = head;
    while (maybe_cur) |cur| {
        const nxt = cur.next orelse break;
        if (cur.free and nxt.free) {
            cur.size += @sizeOf(Block) + nxt.size;
            cur.next = nxt.next;
        } else {
            maybe_cur = nxt;
        }
    }
    heap_lock.unlock();
}

pub export fn heap_stats(total: ?*u64, used: ?*u64) callconv(.c) void {
    var t: u64 = 0;
    var u: u64 = 0;
    heap_lock.lock();
    var maybe_cur = head;
    while (maybe_cur) |cur| {
        t += cur.size;
        if (!cur.free) u += cur.size;
        maybe_cur = cur.next;
    }
    heap_lock.unlock();
    if (total) |tp| tp.* = t;
    if (used) |up| up.* = u;
}
