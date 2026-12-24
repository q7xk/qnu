#include <qnu/panic.h>
#include <qnu/log.h>
#include <qnu/hal.h>

static u32 panic_error_count = 0;

/* ANSI blue screen (bright white text on blue background) */
#define BSOD_START "\033[44;97m\033[2J\033[H"
#define BSOD_END   "\033[0m"

static void bsod_line(const char *s) {
    log_write("\033[44;97m");
    log_write(s);
    log_write("\033[K\n");
}

static void draw_qr_center(void) {
    /* Compact QR code pointing to https://github.com/q7xk/qnu */
    static const char *const qr[] = {
        "        ██████████████  ██  ████  ██████████████",
        "        ██          ██  ████  ██  ██          ██",
        "        ██  ██████  ██    ██      ██  ██████  ██",
        "        ██  ██████  ██  ██  ████  ██  ██████  ██",
        "        ██  ██████  ██    ████    ██  ██████  ██",
        "        ██          ██  ████  ██  ██          ██",
        "        ██████████████  ██  ██ █  ██████████████",
        "                        ██  ████                ",
        "        ████  ████  ██  ████  ██  ██  ████  ██  ",
        "          ██    ██  ██████    ████    ██    ████",
        "        ██  ██████  ██  ██  ████  ██████  ██    ",
        "                        ████  ██    ██  ████  ██",
        "        ██████████████  ██  ████  ██  ████  ██  ",
        "        ██          ██  ████  ██    ████    ████",
        "        ██  ██████  ██    ██  ██  ██  ██  ██    ",
        "        ██  ██████  ██  ████  ██████    ████  ██",
        "        ██  ██████  ██  ██    ██  ██  ██████    ",
        "        ██          ██    ██████  ██  ██    ██  ",
        "        ██████████████  ██  ██  ████    ██  ████",
    };
    for (usize i = 0; i < sizeof(qr) / sizeof(qr[0]); i++) {
        bsod_line(qr[i]);
    }
    bsod_line("");
    bsod_line("        Scan or visit: https://github.com/q7xk/qnu");
}

__attribute__((noreturn)) static void panic_halt(void) {
    log_write(BSOD_END);
    hal_irq_disable();
    for (;;) {
        hal_cpu_halt();
    }
}

static void bsod_header(void) {
    log_write(BSOD_START);
    bsod_line("");
    bsod_line("  ============================================================");
    bsod_line("                     QNU KERNEL PANIC :(                      ");
    bsod_line("  ============================================================");
    bsod_line("");
    draw_qr_center();
    bsod_line("");
}

void panic_multi(const char *const *msgs, usize count) {
    panic_error_count += (u32)(count > 0 ? count : 1);
    bsod_header();
    log_printf("  I have 1 good and %u bad news:\n", panic_error_count);
    bsod_line("  Good News:");
    bsod_line("  I found the error yay :D");
    bsod_line("  Bad News:");
    if (msgs && count > 0) {
        for (usize i = 0; i < count; i++) {
            log_printf("  - %s\n", msgs[i] ? msgs[i] : "unknown error");
        }
    } else {
        bsod_line("  - unknown error");
    }
    bsod_line("");
    panic_halt();
}

__attribute__((noreturn)) void panic(const char *msg) {
    panic_error_count++;
    bsod_header();
    log_printf("  I have 1 good and %u bad news:\n", panic_error_count);
    bsod_line("  Good News:");
    bsod_line("  I found the error yay :D");
    bsod_line("  Bad News:");
    log_printf("  %s\n", msg ? msg : "unknown error");
    bsod_line("");
    panic_halt();
}

void qnu_assert(bool cond, const char *expr, const char *file, int line) {
    if (!cond) {
        log_printf("[ASSERT] %s at %s:%d\n", expr ? expr : "?", file ? file : "?", line);
        panic(expr ? expr : "assertion failed");
    }
}
