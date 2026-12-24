#include <qnu/posix.h>
#include <qnu/log.h>

const char *posix_errno_str(i32 err) {
    if (err < 0) err = -err;
    switch (err) {
        case 0:                return "OK";
        case QNU_EPERM:        return "EPERM";
        case QNU_ENOENT:       return "ENOENT";
        case QNU_ESRCH:        return "ESRCH";
        case QNU_EINTR:        return "EINTR";
        case QNU_EIO:          return "EIO";
        case QNU_EBADF:        return "EBADF";
        case QNU_EAGAIN:       return "EAGAIN";
        case QNU_ENOMEM:       return "ENOMEM";
        case QNU_EACCES:       return "EACCES";
        case QNU_EFAULT:       return "EFAULT";
        case QNU_EEXIST:       return "EEXIST";
        case QNU_ENODEV:       return "ENODEV";
        case QNU_ENOTDIR:      return "ENOTDIR";
        case QNU_EISDIR:       return "EISDIR";
        case QNU_EINVAL:       return "EINVAL";
        case QNU_ENOTTY:       return "ENOTTY";
        case QNU_ENOSYS:       return "ENOSYS";
        case QNU_EAFNOSUPPORT: return "EAFNOSUPPORT";
        default:               return "EUNKNOWN";
    }
}

void posix_init(void) {
    log_ok("POSIX compatibility layer initialized");
}
