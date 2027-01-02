// kernel/mm/vmm.zig: x86_64 virtual memory paging in Zig (vmm_pte_flags, vmm_range_ok, vmm_find_free).
const PAGE_SIZE: u64 = 4096;
const PTE_PRESENT: u64 = 1 << 0;
const PTE_WRITE: u64 = 1 << 1;
const PTE_USER: u64 = 1 << 2;
const PTE_NX: u64 = 1 << 63;
const ADDR_MASK: u64 = 0x000FFFFFFFFFF000;
const USER_LIMIT: u64 = 0x0000800000000000;

const VM_WRITE: u64 = 2;
const VM_EXEC: u64 = 4;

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

extern fn boot_info_get() callconv(.c) *const QnuBootInfo;
extern fn pmm_alloc_page() callconv(.c) ?*anyopaque;
extern fn pmm_free_page(page: ?*anyopaque) callconv(.c) void;
extern fn log_ok(msg: [*:0]const u8) callconv(.c) void;
extern fn panic(msg: [*:0]const u8) callconv(.c) noreturn;

var pml4: ?[*]u64 = null;
var hhdm: u64 = 0;
var kernel_cr3: u64 = 0;

inline fn readCr3() u64 {
    return asm volatile ("mov %%cr3, %[ret]"
        : [ret] "=r" (-> u64),
    );
}

inline fn writeCr3(val: u64) void {
    asm volatile ("mov %[val], %%cr3"
        :
        : [val] "r" (val),
        : .{ .memory = true }
    );
}

inline fn invlpg(virt: u64) void {
    asm volatile ("invlpg (%[va])"
        :
        : [va] "r" (virt),
        : .{ .memory = true }
    );
}

// Intermediate page-table pages are kernel metadata: never user-accessible.
// Only the leaf PTE carries PTE_USER.
fn getNext(table: [*]u64, idx: usize, alloc: bool) ?[*]u64 {
    if ((table[idx] & PTE_PRESENT) != 0) {
        return @ptrFromInt((table[idx] & ADDR_MASK) +% hhdm);
    }
    if (!alloc) return null;
    const p = pmm_alloc_page() orelse return null;
    table[idx] = (@intFromPtr(p) -% hhdm) | PTE_PRESENT | PTE_WRITE;
    return @ptrCast(@alignCast(p));
}

fn vmmWalk(cr3: u64, virt: u64, alloc: bool) ?*u64 {
    if (cr3 == 0) return null;
    const root: [*]u64 = @ptrFromInt(cr3 +% hhdm);
    const pdpt = getNext(root, @intCast((virt >> 39) & 0x1FF), alloc) orelse return null;
    const pd = getNext(pdpt, @intCast((virt >> 30) & 0x1FF), alloc) orelse return null;
    const pt = getNext(pd, @intCast((virt >> 21) & 0x1FF), alloc) orelse return null;
    return &pt[@intCast((virt >> 12) & 0x1FF)];
}

pub export fn vmm_pte_flags(prot: u64) callconv(.c) u64 {
    var f: u64 = PTE_PRESENT | PTE_USER;
    if ((prot & VM_WRITE) != 0) f |= PTE_WRITE;
    // if ((prot & VM_EXEC) == 0) f |= PTE_NX; // TEMP debug
    return f;
}

pub export fn vmm_range_ok(cr3: u64, addr: u64, len: u64, need: u64) callconv(.c) bool {
    if (len == 0) return true;
    const end = addr +% len;
    if (addr >= USER_LIMIT or end < addr or end > USER_LIMIT) return false;
    var va = addr & ~(PAGE_SIZE - 1);
    while (va < end) : (va +%= PAGE_SIZE) {
        const pte = vmmWalk(cr3, va, false) orelse return false;
        if ((pte.* & PTE_PRESENT) == 0 or (pte.* & PTE_USER) == 0) return false;
        if ((need & VM_WRITE) != 0 and (pte.* & PTE_WRITE) == 0) return false;
        if ((need & VM_EXEC) != 0 and (pte.* & PTE_NX) != 0) return false;
    }
    return true;
}

pub export fn vmm_find_free(cr3: u64, pages: u64, hint: u64) callconv(.c) u64 {
    if (pages == 0) return 0;
    const map_limit: u64 = 0x00007FFF00000000;
    var start: u64 = if (hint != 0) (hint & ~(PAGE_SIZE - 1)) else 0x60000000;
    if (start < 0x10000000) start = 0x10000000;
    const span = pages *% PAGE_SIZE;
    if (start +% span >= map_limit) return 0;

    var va = start;
    while (va +% span < map_limit) : (va +%= 2 * 1024 * 1024) {
        var free = true;
        var p: u64 = 0;
        while (p < pages) : (p += 1) {
            if (vmmWalk(cr3, va +% p *% PAGE_SIZE, false)) |pte| {
                if ((pte.* & PTE_PRESENT) != 0) {
                    free = false;
                    break;
                }
            }
        }
        if (free) return va;
    }
    return 0;
}

pub export fn vmm_map_anon(cr3: u64, virt: u64, pages: u64, prot: u64) callconv(.c) c_int {
    if (cr3 == 0 or (virt & (PAGE_SIZE - 1)) != 0) return -1;
    const flags = vmm_pte_flags(prot);
    var i: u64 = 0;
    while (i < pages) : (i += 1) {
        const va = virt +% i *% PAGE_SIZE;
        const pte = vmmWalk(cr3, va, true) orelse return -12;
        const page = pmm_alloc_page() orelse return -12;
        pte.* = (@intFromPtr(page) -% hhdm) | flags;
        invlpg(va);
    }
    return 0;
}

pub export fn vmm_unmap(cr3: u64, virt: u64, pages: u64) callconv(.c) c_int {
    if (cr3 == 0 or (virt & (PAGE_SIZE - 1)) != 0) return -1;
    var i: u64 = 0;
    while (i < pages) : (i += 1) {
        const va = virt +% i *% PAGE_SIZE;
        if (vmmWalk(cr3, va, false)) |pte| {
            if ((pte.* & PTE_PRESENT) != 0) {
                pmm_free_page(@ptrFromInt((pte.* & ADDR_MASK) +% hhdm));
                pte.* = 0;
                invlpg(va);
            }
        }
    }
    return 0;
}

pub export fn vmm_protect(cr3: u64, virt: u64, pages: u64, prot: u64) callconv(.c) c_int {
    if (cr3 == 0 or (virt & (PAGE_SIZE - 1)) != 0) return -1;
    const flags = vmm_pte_flags(prot);
    var i: u64 = 0;
    while (i < pages) : (i += 1) {
        const va = virt +% i *% PAGE_SIZE;
        const pte = vmmWalk(cr3, va, false) orelse return -12;
        if ((pte.* & PTE_PRESENT) == 0) return -12;
        pte.* = (pte.* & ADDR_MASK) | flags;
        invlpg(va);
    }
    return 0;
}

pub export fn vmm_map_to(pml4_root: [*]u64, virt: u64, phys: u64, flags: u64) callconv(.c) void {
    const pml4_i: usize = @intCast((virt >> 39) & 0x1FF);
    const pdpt_i: usize = @intCast((virt >> 30) & 0x1FF);
    const pd_i: usize = @intCast((virt >> 21) & 0x1FF);
    const pt_i: usize = @intCast((virt >> 12) & 0x1FF);
    const pdpt = getNext(pml4_root, pml4_i, true) orelse panic("VMM map: out of memory");
    const pd = getNext(pdpt, pdpt_i, true) orelse panic("VMM map: out of memory");
    const pt = getNext(pd, pd_i, true) orelse panic("VMM map: out of memory");
    pt[pt_i] = (phys & ADDR_MASK) | flags | PTE_PRESENT;
    invlpg(virt);
}

pub export fn vmm_map(virt: u64, phys: u64, flags: u64) callconv(.c) void {
    const root = pml4 orelse panic("VMM map: not initialized");
    vmm_map_to(root, virt, phys, flags);
}

pub export fn vmm_get_pml4() callconv(.c) u64 {
    const root = pml4 orelse return 0;
    return @intFromPtr(root) -% hhdm;
}

pub export fn vmm_current_cr3() callconv(.c) u64 {
    return readCr3();
}

pub export fn vmm_new_address_space() callconv(.c) u64 {
    const root = pml4 orelse return 0;
    const raw = pmm_alloc_page() orelse return 0;
    const new_pml4: [*]u64 = @ptrCast(@alignCast(raw));
    var i: usize = 256;
    while (i < 512) : (i += 1) {
        new_pml4[i] = root[i];
    }
    return @intFromPtr(new_pml4) -% hhdm;
}

pub export fn vmm_switch(pml4_phys: u64) callconv(.c) void {
    writeCr3(pml4_phys);
}

pub export fn vmm_switch_kernel() callconv(.c) void {
    writeCr3(kernel_cr3);
}

pub export fn vmm_clone_address_space(parent_cr3: u64) callconv(.c) u64 {
    const src_pml4: [*]u64 = @ptrFromInt(parent_cr3 +% hhdm);
    const dst_pml4_raw = pmm_alloc_page() orelse return 0;
    const dst_pml4: [*]u64 = @ptrCast(@alignCast(dst_pml4_raw));

    var i: usize = 0;
    while (i < 512) : (i += 1) {
        if (i >= 256) {
            dst_pml4[i] = src_pml4[i];
            continue;
        }
        dst_pml4[i] = 0;
        if ((src_pml4[i] & PTE_PRESENT) == 0) continue;
        const src_pdpt: [*]u64 = @ptrFromInt((src_pml4[i] & ADDR_MASK) +% hhdm);
        const dst_pdpt_raw = pmm_alloc_page() orelse return 0;
        const dst_pdpt: [*]u64 = @ptrCast(@alignCast(dst_pdpt_raw));
        dst_pml4[i] = (@intFromPtr(dst_pdpt) -% hhdm) | (src_pml4[i] & ~ADDR_MASK);

        var j: usize = 0;
        while (j < 512) : (j += 1) {
            dst_pdpt[j] = 0;
            if ((src_pdpt[j] & PTE_PRESENT) == 0) continue;
            const src_pd: [*]u64 = @ptrFromInt((src_pdpt[j] & ADDR_MASK) +% hhdm);
            const dst_pd_raw = pmm_alloc_page() orelse return 0;
            const dst_pd: [*]u64 = @ptrCast(@alignCast(dst_pd_raw));
            dst_pdpt[j] = (@intFromPtr(dst_pd) -% hhdm) | (src_pdpt[j] & ~ADDR_MASK);

            var k: usize = 0;
            while (k < 512) : (k += 1) {
                dst_pd[k] = 0;
                if ((src_pd[k] & PTE_PRESENT) == 0) continue;
                const src_pt: [*]u64 = @ptrFromInt((src_pd[k] & ADDR_MASK) +% hhdm);
                const dst_pt_raw = pmm_alloc_page() orelse return 0;
                const dst_pt: [*]u64 = @ptrCast(@alignCast(dst_pt_raw));
                dst_pd[k] = (@intFromPtr(dst_pt) -% hhdm) | (src_pd[k] & ~ADDR_MASK);

                var l: usize = 0;
                while (l < 512) : (l += 1) {
                    dst_pt[l] = 0;
                    if ((src_pt[l] & PTE_PRESENT) == 0) continue;
                    const new_page = pmm_alloc_page() orelse return 0;
                    const s: [*]const u8 = @ptrFromInt((src_pt[l] & ADDR_MASK) +% hhdm);
                    const d: [*]u8 = @ptrCast(new_page);
                    var b: usize = 0;
                    while (b < PAGE_SIZE) : (b += 1) {
                        d[b] = s[b];
                    }
                    dst_pt[l] = (@intFromPtr(new_page) -% hhdm) | (src_pt[l] & ~ADDR_MASK);
                }
            }
        }
    }
    return @intFromPtr(dst_pml4) -% hhdm;
}

pub export fn vmm_destroy_address_space(cr3: u64) callconv(.c) void {
    if (cr3 == 0 or cr3 == kernel_cr3) return;
    const root: [*]u64 = @ptrFromInt(cr3 +% hhdm);
    var i: usize = 0;
    while (i < 256) : (i += 1) {
        if ((root[i] & PTE_PRESENT) == 0) continue;
        const pdpt: [*]u64 = @ptrFromInt((root[i] & ADDR_MASK) +% hhdm);
        var j: usize = 0;
        while (j < 512) : (j += 1) {
            if ((pdpt[j] & PTE_PRESENT) == 0) continue;
            const pd: [*]u64 = @ptrFromInt((pdpt[j] & ADDR_MASK) +% hhdm);
            var k: usize = 0;
            while (k < 512) : (k += 1) {
                if ((pd[k] & PTE_PRESENT) == 0) continue;
                const pt: [*]u64 = @ptrFromInt((pd[k] & ADDR_MASK) +% hhdm);
                var l: usize = 0;
                while (l < 512) : (l += 1) {
                    if ((pt[l] & PTE_PRESENT) != 0) {
                        pmm_free_page(@ptrFromInt((pt[l] & ADDR_MASK) +% hhdm));
                    }
                }
                pmm_free_page(@ptrFromInt((pd[k] & ADDR_MASK) +% hhdm));
            }
            pmm_free_page(@ptrFromInt((pdpt[j] & ADDR_MASK) +% hhdm));
        }
        pmm_free_page(@ptrFromInt((root[i] & ADDR_MASK) +% hhdm));
    }
    pmm_free_page(@ptrFromInt(cr3 +% hhdm));
}

pub export fn vmm_map_trampoline(pml4_phys: u64, virt: u64, code: [*]const u8, len: u64) callconv(.c) void {
    const page = pmm_alloc_page() orelse return;
    const dst: [*]u8 = @ptrCast(page);
    var i: u64 = 0;
    while (i < len) : (i += 1) {
        dst[i] = code[i];
    }
    vmm_map_to(@ptrFromInt(pml4_phys +% hhdm), virt, @intFromPtr(page) -% hhdm, 0x7);
}

pub export fn vmm_init() callconv(.c) void {
    hhdm = boot_info_get().hhdm_offset;
    const cr3 = readCr3();
    kernel_cr3 = cr3;
    pml4 = @ptrFromInt(cr3 +% hhdm);
    log_ok("VMM initialized");
}
