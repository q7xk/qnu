// kernel/rust/src/kalloc.rs: Rust global allocator backed by the C kernel heap.
use core::alloc::{GlobalAlloc, Layout};
use core::mem::size_of;

extern "C" {
    fn kmalloc(size: usize) -> *mut u8;
    fn kfree(ptr: *mut u8);
}

/* The Zig free-list heap returns 16-byte aligned blocks. Layouts needing
 * stricter alignment are satisfied by over-allocating and storing the raw
 * kmalloc pointer immediately before the aligned address. */
const HEAP_ALIGN: usize = 16;
const HEADER: usize = if HEAP_ALIGN > size_of::<*mut u8>() {
    HEAP_ALIGN
} else {
    size_of::<*mut u8>()
};

pub struct KernelAlloc;

unsafe impl GlobalAlloc for KernelAlloc {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        let size = layout.size();
        if size == 0 {
            return core::ptr::null_mut();
        }
        if layout.align() <= HEAP_ALIGN {
            return kmalloc(size);
        }
        let Some(total) = size.checked_add(layout.align() - 1 + HEADER) else {
            return core::ptr::null_mut();
        };
        let raw = kmalloc(total);
        if raw.is_null() {
            return core::ptr::null_mut();
        }
        let start = raw as usize + HEADER;
        let aligned = (start + layout.align() - 1) & !(layout.align() - 1);
        let slot = aligned - size_of::<*mut u8>();
        (slot as *mut *mut u8).write_unaligned(raw);
        aligned as *mut u8
    }

    unsafe fn dealloc(&self, ptr: *mut u8, layout: Layout) {
        if ptr.is_null() {
            return;
        }
        if layout.align() <= HEAP_ALIGN {
            kfree(ptr);
        } else {
            let slot = ptr as usize - size_of::<*mut u8>();
            let raw = (slot as *const *mut u8).read_unaligned();
            kfree(raw);
        }
    }
}
