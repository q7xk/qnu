#include <qnu/mm.h>
#include <qnu/log.h>
#include <qnu/panic.h>
#include <qnu/boot.h>

#define PAGE_SIZE 4096
#define PTE_PRESENT (1ULL<<0)
#define PTE_WRITE   (1ULL<<1)
#define PTE_USER    (1ULL<<2)
#define PTE_NX      (1ULL<<63)
#define ADDR_MASK   0x000FFFFFFFFFF000ULL
#define USER_LIMIT  0x0000800000000000ULL

static u64 *pml4;
static u64 hhdm;
static u64 kernel_cr3;

static inline u64 read_cr3(void) { u64 v; __asm__ volatile("mov %%cr3,%0":"=r"(v)); return v; }
static inline void write_cr3(u64 v) { __asm__ volatile("mov %0,%%cr3"::"r"(v):"memory"); }

/* x86 requires U/S=1 at EVERY paging level for Ring-3 access, so
 * intermediate entries on the path to a user mapping must carry
 * PTE_USER (the previous "leaf-only USER" rule made all user accesses
 * fault). This is safe: USER on an intermediate only permits the
 * traversal walk; the table pages themselves are never mapped as
 * user leaves. Kernel-only mappings keep supervisor-only intermediates
 * because their subtrees live in the disjoint kernel half (PML4 256+).
 * When an entry already exists and user access is requested, upgrade
 * it in place (never downgrade). */
static u64 *get_next(u64 *table, u64 idx, bool alloc, bool user) {
    if (table[idx] & PTE_PRESENT) {
        if (user) table[idx] |= PTE_USER;
        return (u64 *)((table[idx] & ADDR_MASK) + hhdm);
    }
    if (!alloc) return NULL;
    void *p = pmm_alloc_page();
    if (!p) return NULL;
    table[idx] = ((u64)p - hhdm) | PTE_PRESENT | PTE_WRITE | (user ? PTE_USER : 0);
    return (u64 *)p;
}

/* Return the leaf PTE for virt, or NULL when any level is absent.
 * Used for user-space ranges, so intermediates are user-accessible. */
static u64 *vmm_walk(u64 cr3, u64 virt, bool alloc) {
    if (!cr3) return NULL;
    u64 *root = (u64 *)(cr3 + hhdm);
    u64 *pdpt = get_next(root, (virt >> 39) & 0x1FF, alloc, true);
    if (!pdpt) return NULL;
    u64 *pd = get_next(pdpt, (virt >> 30) & 0x1FF, alloc, true);
    if (!pd) return NULL;
    u64 *pt = get_next(pd, (virt >> 21) & 0x1FF, alloc, true);
    if (!pt) return NULL;
    return &pt[(virt >> 12) & 0x1FF];
}

u64 vmm_pte_flags(u64 prot) {
    u64 f = PTE_PRESENT | PTE_USER;
    if (prot & VM_WRITE) f |= PTE_WRITE;
    if (!(prot & VM_EXEC)) f |= PTE_NX;  /* data/stack pages are never executable */
    return f;
}

static inline u64 prot_flags(u64 prot) { return vmm_pte_flags(prot); }

bool vmm_range_ok(u64 cr3, u64 addr, u64 len, u64 need) {
    if (len == 0) return true;
    if (addr >= USER_LIMIT || addr + len < addr || addr + len > USER_LIMIT) return false;
    for (u64 va = addr & ~((u64)PAGE_SIZE - 1); va < addr + len; va += PAGE_SIZE) {
        u64 *pte = vmm_walk(cr3, va, false);
        if (!pte || !(*pte & PTE_PRESENT) || !(*pte & PTE_USER)) return false;
        if ((need & VM_WRITE) && !(*pte & PTE_WRITE)) return false;
        if ((need & VM_EXEC) && (*pte & PTE_NX)) return false;
    }
    return true;
}

u64 vmm_find_free(u64 cr3, u64 pages, u64 hint) {
    if (pages == 0) return 0;
    u64 start = hint ? (hint & ~((u64)PAGE_SIZE - 1)) : 0x60000000ULL;
    if (start < 0x10000000ULL) start = 0x10000000ULL;
    if (start + pages * PAGE_SIZE >= 0x00007FFF00000000ULL) return 0;
    for (u64 va = start; va + pages * PAGE_SIZE < 0x00007FFF00000000ULL; va += 2 * 1024 * 1024) {
        bool free = true;
        for (u64 p = 0; p < pages; p++) {
            u64 *pte = vmm_walk(cr3, va + p * PAGE_SIZE, false);
            if (pte && (*pte & PTE_PRESENT)) { free = false; break; }
        }
        if (free) return va;
    }
    return 0;
}

int vmm_map_anon(u64 cr3, u64 virt, u64 pages, u64 prot) {
    if (!cr3 || (virt & (PAGE_SIZE - 1))) return -1;
    u64 flags = prot_flags(prot);
    for (u64 i = 0; i < pages; i++) {
        u64 *pte = vmm_walk(cr3, virt + i * PAGE_SIZE, true);
        if (!pte) return -12;
        void *page = pmm_alloc_page();
        if (!page) return -12;
        *pte = ((u64)page - hhdm) | flags;
        __asm__ volatile("invlpg (%0)" :: "r"(virt + i * PAGE_SIZE) : "memory");
    }
    return 0;
}

int vmm_unmap(u64 cr3, u64 virt, u64 pages) {
    if (!cr3 || (virt & (PAGE_SIZE - 1))) return -1;
    for (u64 i = 0; i < pages; i++) {
        u64 va = virt + i * PAGE_SIZE;
        u64 *pte = vmm_walk(cr3, va, false);
        if (pte && (*pte & PTE_PRESENT)) {
            pmm_free_page((void *)((u64)(*pte & ADDR_MASK) + hhdm));
            *pte = 0;
            __asm__ volatile("invlpg (%0)" :: "r"(va) : "memory");
        }
    }
    return 0;
}

int vmm_protect(u64 cr3, u64 virt, u64 pages, u64 prot) {
    if (!cr3 || (virt & (PAGE_SIZE - 1))) return -1;
    u64 flags = prot_flags(prot);
    for (u64 i = 0; i < pages; i++) {
        u64 va = virt + i * PAGE_SIZE;
        u64 *pte = vmm_walk(cr3, va, false);
        if (!pte || !(*pte & PTE_PRESENT)) return -12;
        *pte = (*pte & ADDR_MASK) | flags;
        __asm__ volatile("invlpg (%0)" :: "r"(va) : "memory");
    }
    return 0;
}

void vmm_map_to(u64 *pml4_root, u64 virt, u64 phys, u64 flags) {
    u64 pml4_i = (virt >> 39) & 0x1FF;
    u64 pdpt_i = (virt >> 30) & 0x1FF;
    u64 pd_i   = (virt >> 21) & 0x1FF;
    u64 pt_i   = (virt >> 12) & 0x1FF;
    bool user = (flags & PTE_USER) != 0;
    u64 *pdpt = get_next(pml4_root, pml4_i, true, user);
    u64 *pd   = get_next(pdpt, pdpt_i, true, user);
    u64 *pt   = get_next(pd, pd_i, true, user);
    if (!pdpt || !pd || !pt) panic("VMM map: out of memory");
    pt[pt_i] = (phys & ADDR_MASK) | flags | PTE_PRESENT;
    __asm__ volatile("invlpg (%0)" :: "r"(virt) : "memory");
}

void vmm_map(u64 virt, u64 phys, u64 flags) { vmm_map_to(pml4, virt, phys, flags); }

u64 vmm_get_pml4(void) { return (u64)pml4 - hhdm; }
u64 vmm_current_cr3(void) { return read_cr3(); }

u64 vmm_new_address_space(void) {
    u64 *new_pml4 = (u64 *)pmm_alloc_page();
    if (!new_pml4) return 0;
    for (int i = 256; i < 512; i++) new_pml4[i] = pml4[i];
    return (u64)new_pml4 - hhdm;
}

void vmm_switch(u64 pml4_phys) { write_cr3(pml4_phys); }
void vmm_switch_kernel(void) { write_cr3(kernel_cr3); }

u64 vmm_clone_address_space(u64 parent_cr3) {
    u64 *src_pml4 = (u64 *)(parent_cr3 + hhdm);
    u64 *dst_pml4 = (u64 *)pmm_alloc_page();
    if (!dst_pml4) return 0;
    for (int i = 0; i < 512; i++) {
        if (i >= 256) { dst_pml4[i] = src_pml4[i]; continue; }
        dst_pml4[i] = 0;
        if (!(src_pml4[i] & PTE_PRESENT)) continue;
        u64 *src_pdpt = (u64 *)((src_pml4[i] & ADDR_MASK) + hhdm);
        u64 *dst_pdpt = (u64 *)pmm_alloc_page();
        if (!dst_pdpt) return 0;
        dst_pml4[i] = ((u64)dst_pdpt - hhdm) | (src_pml4[i] & ~ADDR_MASK);
        for (int j = 0; j < 512; j++) {
            dst_pdpt[j] = 0;
            if (!(src_pdpt[j] & PTE_PRESENT)) continue;
            u64 *src_pd = (u64 *)((src_pdpt[j] & ADDR_MASK) + hhdm);
            u64 *dst_pd = (u64 *)pmm_alloc_page();
            if (!dst_pd) return 0;
            dst_pdpt[j] = ((u64)dst_pd - hhdm) | (src_pdpt[j] & ~ADDR_MASK);
            for (int k = 0; k < 512; k++) {
                dst_pd[k] = 0;
                if (!(src_pd[k] & PTE_PRESENT)) continue;
                u64 *src_pt = (u64 *)((src_pd[k] & ADDR_MASK) + hhdm);
                u64 *dst_pt = (u64 *)pmm_alloc_page();
                if (!dst_pt) return 0;
                dst_pd[k] = ((u64)dst_pt - hhdm) | (src_pd[k] & ~ADDR_MASK);
                for (int l = 0; l < 512; l++) {
                    dst_pt[l] = 0;
                    if (!(src_pt[l] & PTE_PRESENT)) continue;
                    void *new_page = pmm_alloc_page();
                    if (!new_page) return 0;
                    const u8 *s = (const u8 *)((src_pt[l] & ADDR_MASK) + hhdm);
                    u8 *d = (u8 *)new_page;
                    for (int b = 0; b < PAGE_SIZE; b++) d[b] = s[b];
                    dst_pt[l] = ((u64)new_page - hhdm) | (src_pt[l] & ~ADDR_MASK);
                }
            }
        }
    }
    return (u64)dst_pml4 - hhdm;
}

void vmm_destroy_address_space(u64 cr3) {
    if (!cr3 || cr3 == kernel_cr3) return;
    u64 *root = (u64 *)(cr3 + hhdm);
    for (int i = 0; i < 256; i++) {
        if (!(root[i] & PTE_PRESENT)) continue;
        u64 *pdpt = (u64 *)((root[i] & ADDR_MASK) + hhdm);
        for (int j = 0; j < 512; j++) {
            if (!(pdpt[j] & PTE_PRESENT)) continue;
            u64 *pd = (u64 *)((pdpt[j] & ADDR_MASK) + hhdm);
            for (int k = 0; k < 512; k++) {
                if (!(pd[k] & PTE_PRESENT)) continue;
                u64 *pt = (u64 *)((pd[k] & ADDR_MASK) + hhdm);
                for (int l = 0; l < 512; l++)
                    if (pt[l] & PTE_PRESENT)
                        pmm_free_page((void *)((pt[l] & ADDR_MASK) + hhdm));
                pmm_free_page((void *)((pd[k] & ADDR_MASK) + hhdm));
            }
            pmm_free_page((void *)((pdpt[j] & ADDR_MASK) + hhdm));
        }
        pmm_free_page((void *)((root[i] & ADDR_MASK) + hhdm));
    }
    pmm_free_page((void *)(cr3 + hhdm));
}

void vmm_map_trampoline(u64 pml4_phys, u64 virt, const u8 *code, u64 len) {
    void *page = pmm_alloc_page();
    if (!page) return;
    for (u64 i = 0; i < len; i++) ((u8 *)page)[i] = code[i];
    vmm_map_to((u64 *)(pml4_phys + hhdm), virt, (u64)page - hhdm, 0x7);
}

void vmm_init(void) {
    hhdm = boot_info_get()->hhdm_offset;
    u64 cr3 = read_cr3();
    kernel_cr3 = cr3;
    pml4 = (u64 *)(cr3 + hhdm);
    log_ok("VMM initialized");
}
