#ifndef QNU_POSIX_H
#define QNU_POSIX_H

#include <qnu/types.h>

/* Standard POSIX errno values (Linux/x86_64 numbering). */
#define QNU_EPERM        1
#define QNU_ENOENT       2
#define QNU_ESRCH        3
#define QNU_EINTR        4
#define QNU_EIO          5
#define QNU_EBADF        9
#define QNU_EAGAIN       11
#define QNU_ENOMEM       12
#define QNU_EACCES       13
#define QNU_EFAULT       14
#define QNU_EEXIST       17
#define QNU_ENODEV       19
#define QNU_ENOTDIR      20
#define QNU_EISDIR       21
#define QNU_EINVAL       22
#define QNU_ENOTTY       25
#define QNU_ENOSYS       38
#define QNU_EAFNOSUPPORT 97

/* Standard POSIX signal numbers. */
#define QNU_SIGHUP       1
#define QNU_SIGINT       2
#define QNU_SIGQUIT      3
#define QNU_SIGILL       4
#define QNU_SIGABRT      6
#define QNU_SIGFPE       8
#define QNU_SIGKILL      9
#define QNU_SIGSEGV      11
#define QNU_SIGPIPE      13
#define QNU_SIGALRM      14
#define QNU_SIGTERM      15
#define QNU_SIGCHLD      17
#define QNU_SIGCONT      18
#define QNU_SIGSTOP      19
#define QNU_SIGTSTP      20

const char *posix_errno_str(i32 err);
void posix_init(void);

#endif
