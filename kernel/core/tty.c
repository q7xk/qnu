// kernel/core/tty.c: terminal line discipline state (tty_init, tty_get, tty_push_in).
#include <qnu/tty.h>
#include <qnu/signal.h>
#include <qnu/console.h>
#include <qnu/serial.h>
#include <qnu/log.h>

static tty_t main_tty;

void tty_init(void) {
    main_tty.flags = TTY_ICANON | TTY_ECHO | TTY_ISIG;
    main_tty.fg_pgid = 1;
    main_tty.sid = 1;
    main_tty.in_head = 0;
    main_tty.in_tail = 0;
    main_tty.line_len = 0;
    log_ok("TTY subsystem initialized (canonical/raw, job control)");
}

tty_t *tty_get(void) {
    return &main_tty;
}

static void tty_push_in(char c) {
    u32 next = (main_tty.in_head + 1) % TTY_BUF_SIZE;
    if (next != main_tty.in_tail) {
        main_tty.in_buf[main_tty.in_head] = c;
        main_tty.in_head = next;
    }
}

void tty_input_char(char c) {
    if (main_tty.flags & TTY_ISIG) {
        if (c == 0x03) { /* Ctrl-C */
            if (main_tty.flags & TTY_ECHO) tty_write("^C\n", 3);
            signal_kill_pgid(main_tty.fg_pgid, POSIX_SIGINT);
            main_tty.line_len = 0;
            return;
        }
        if (c == 0x1A) { /* Ctrl-Z */
            if (main_tty.flags & TTY_ECHO) tty_write("^Z\n", 3);
            signal_kill_pgid(main_tty.fg_pgid, POSIX_SIGTSTP);
            return;
        }
        if (c == 0x1C) { /* Ctrl-\ */
            if (main_tty.flags & TTY_ECHO) tty_write("^\\\n", 3);
            signal_kill_pgid(main_tty.fg_pgid, POSIX_SIGQUIT);
            main_tty.line_len = 0;
            return;
        }
    }

    if (main_tty.flags & TTY_ICANON) {
        if (c == '\b' || c == 0x7F) {
            if (main_tty.line_len > 0) {
                main_tty.line_len--;
                if (main_tty.flags & TTY_ECHO) tty_write("\b \b", 3);
            }
            return;
        }
        if (main_tty.flags & TTY_ECHO) tty_write(&c, 1);
        if (main_tty.line_len < sizeof(main_tty.line_buf) - 1) {
            main_tty.line_buf[main_tty.line_len++] = c;
        }
        if (c == '\n' || c == '\r') {
            for (u32 i = 0; i < main_tty.line_len; i++) {
                tty_push_in(main_tty.line_buf[i]);
            }
            main_tty.line_len = 0;
        }
    } else {
        if (main_tty.flags & TTY_ECHO) tty_write(&c, 1);
        tty_push_in(c);
    }
}

int tty_read(char *buf, u32 len) {
    if (!buf) return -1;
    u32 n = 0;
    while (n < len && main_tty.in_tail != main_tty.in_head) {
        buf[n++] = main_tty.in_buf[main_tty.in_tail];
        main_tty.in_tail = (main_tty.in_tail + 1) % TTY_BUF_SIZE;
    }
    return (int)n;
}

int tty_write(const char *buf, u32 len) {
    if (!buf) return -1;
    for (u32 i = 0; i < len; i++) {
        console_putc(buf[i]);
        serial_putc(buf[i]);
    }
    return (int)len;
}

int tty_set_pgid(int pgid) {
    if (pgid <= 0) return -1;
    main_tty.fg_pgid = pgid;
    return 0;
}

int tty_get_pgid(void) {
    return main_tty.fg_pgid;
}
