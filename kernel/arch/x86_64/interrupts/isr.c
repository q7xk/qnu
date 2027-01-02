#include <qnu/types.h>
#include <qnu/frame.h>
#include <qnu/log.h>
#include <qnu/panic.h>
#include <qnu/boot.h>

static const char *exc_names[32] = {
    "Divide-by-zero","Debug","NMI","Breakpoint","Overflow","Bound Range","Invalid Opcode",
    "Device Not Available","Double Fault","Coprocessor Segment Overrun","Invalid TSS",
    "Segment Not Present","Stack-Segment Fault","General Protection Fault","Page Fault",
    "Reserved","x87 Floating-Point","Alignment Check","Machine Check","SIMD FP",
    "Virtualization","Control Protection","Reserved","Reserved","Reserved","Reserved",
    "Reserved","Reserved","Hypervisor Injection","VMM Communication","Security","Reserved"
};

void isr_handler(task_frame_t *f) {
    if (f->vector < 32) {
        log_printf("\n[EXCEPTION] %s (#%lu) err=%lx rip=%lx rsp=%lx\n",
            exc_names[f->vector], f->vector, f->error_code, f->rip, f->rsp);
        if (f->vector == 14) {
            u64 cr2;
            __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
            u64 cr3;
            __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
            log_printf("CR2=%lx CR3=%lx CS=%lx RFLAGS=%lx\n", cr2, cr3, f->cs, f->rflags);
            u32 elo, ehi;
            __asm__ volatile("rdmsr" : "=a"(elo), "=d"(ehi) : "c"(0xC0000080));
            log_printf("EFER=%x%x\n", ehi, elo);
            u64 hhdm = boot_info_get()->hhdm_offset;
            u64 *pml4 = (u64 *)(cr3 + hhdm);
            u64 e0 = pml4[(cr2 >> 39) & 0x1FF];
            log_printf("PML4=%lx\n", e0);
            if (e0 & 1) {
                u64 *pdpt = (u64 *)((e0 & 0x000FFFFFFFFFF000ULL) + hhdm);
                u64 e1 = pdpt[(cr2 >> 30) & 0x1FF];
                log_printf("PDPT=%lx\n", e1);
                if (e1 & 1) {
                    u64 *pd = (u64 *)((e1 & 0x000FFFFFFFFFF000ULL) + hhdm);
                    u64 e2 = pd[(cr2 >> 21) & 0x1FF];
                    log_printf("PD=%lx\n", e2);
                    if (e2 & 1) {
                        u64 *pt = (u64 *)((e2 & 0x000FFFFFFFFFF000ULL) + hhdm);
                        log_printf("PTE=%lx\n", pt[(cr2 >> 12) & 0x1FF]);
                    }
                }
            }
        }
        panic("Unhandled CPU exception");
    }
}
