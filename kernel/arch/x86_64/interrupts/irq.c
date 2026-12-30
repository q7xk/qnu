#include <qnu/types.h>
#include <qnu/frame.h>
#include <qnu/log.h>
#include <qnu/io.h>
#include <qnu/lapic.h>
#include <qnu/ioapic.h>

void pic_eoi(u8 irq);
void pit_tick(void);
void keyboard_irq(void);
void mouse_irq(void);
void sched_tick(void);
bool lapic_timer_active(void);

#define MAX_IRQ 16
static void (*irq_handlers[MAX_IRQ])(void);

void irq_register(u8 irq, void (*handler)(void)) {
    if (irq < MAX_IRQ) irq_handlers[irq] = handler;
}

void irq_handler(task_frame_t *f) {
    u8 irq = (u8)(f->vector - 32);
    if (irq < MAX_IRQ && irq_handlers[irq]) irq_handlers[irq]();
    if (irq == 0) { pit_tick(); sched_tick(); }
    if (irq == 1) { keyboard_irq(); }
    if (irq == 12) { mouse_irq(); }
    /* Always EOI the 8259 PIC for legacy IRQs (PIT, PS/2 kbd/mouse) so older
       hardware never latches after the first interrupt when IOAPIC is active. */
    if (irq < MAX_IRQ) pic_eoi(irq);
    if (ioapic_active()) lapic_eoi();
}
