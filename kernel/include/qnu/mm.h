// kernel/include/qnu/mm.h: defines pmm_init, pmm_alloc_page, pmm_alloc_pages.
#ifndef QNU_MM_H
#define QNU_MM_H
#include <qnu/types.h>
void pmm_init(void);
void *pmm_alloc_page(void);
void *pmm_alloc_pages(u64 count);
void pmm_free_page(void *page);
u64 pmm_free_pages(void);

void vmm_init(void);
void vmm_map(u64 virt, u64 phys, u64 flags);
void vmm_map_to(u64 *pml4_root, u64 virt, u64 phys, u64 flags);
u64 vmm_new_address_space(void);
void vmm_switch(u64 pml4_phys);
void vmm_switch_kernel(void);
u64 vmm_get_pml4(void);
u64 vmm_current_cr3(void);

/* Process lifecycle helpers for real user tasks. */
u64 vmm_clone_address_space(u64 parent_cr3);
void vmm_destroy_address_space(u64 cr3);
void vmm_map_trampoline(u64 pml4_phys, u64 virt, const u8 *code, u64 len);

/* Protection bits used by mmap/mprotect and user-range validation. */
#define VM_READ  1
#define VM_WRITE 2
#define VM_EXEC  4
#define VM_USER  8

u64 vmm_pte_flags(u64 prot);
bool vmm_range_ok(u64 cr3, u64 addr, u64 len, u64 need);
u64 vmm_find_free(u64 cr3, u64 pages, u64 hint);
int vmm_map_anon(u64 cr3, u64 virt, u64 pages, u64 prot);
int vmm_unmap(u64 cr3, u64 virt, u64 pages);
int vmm_protect(u64 cr3, u64 virt, u64 pages, u64 prot);

void heap_init(void);
void *kmalloc(size_t size);
void kfree(void *ptr);
void heap_stats(u64 *total, u64 *used);
#endif
