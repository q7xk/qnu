#include <qnu/panic.h>
#include <qnu/log.h>
#include <qnu/hal.h>

static u32 panic_error_count = 0;

__attribute__((noreturn)) static void panic_halt(void) {
    hal_irq_disable();
    for (;;) {
        hal_cpu_halt();
    }
}

void panic_multi(const char *const *msgs, usize count) {
    panic_error_count += (u32)(count > 0 ? count : 1);
    log_printf("\nI have 1 good and %u bad news:\n", panic_error_count);
    log_write("Good News:\n");
    log_write("I found the error yay :D\n");
    log_write("Bad News:\n");
    if (msgs && count > 0) {
        for (usize i = 0; i < count; i++) {
            log_printf("- %s\n", msgs[i] ? msgs[i] : "unknown error");
        }
    } else {
        log_write("- unknown error\n");
    }
    panic_halt();
}

__attribute__((noreturn)) void panic(const char *msg) {
    panic_error_count++;
    log_printf("\nI have 1 good and %u bad news:\n", panic_error_count);
    log_write("Good News:\n");
    log_write("I found the error yay :D\n");
    log_write("Bad News:\n");
    log_printf("%s\n", msg ? msg : "unknown error");
    panic_halt();
}

void qnu_assert(bool cond, const char *expr, const char *file, int line) {
    if (!cond) {
        log_printf("[ASSERT] %s at %s:%d\n", expr ? expr : "?", file ? file : "?", line);
        panic(expr ? expr : "assertion failed");
    }
}
