#include <qnu/syscall.h>
#include <qnu/log.h>
#include <qnu/vfs.h>
#include <qnu/mm.h>
#include <qnu/proc.h>
#include <qnu/sched.h>
#include <qnu/boot.h>
#include <qnu/uaccess.h>
#include <qnu/tty.h>

#define MAX_FD PROC_FD_MAX
#define PIPE_BUF 1024
typedef struct { u8 buf[PIPE_BUF]; u32 r, w, count; int readers, writers; } pipe_t;

static inline void wrmsr(u32 msr, u64 val) {
    u32 lo = val & 0xFFFFFFFF, hi = val >> 32;
    __asm__ volatile("wrmsr"::"a"(lo), "d"(hi), "c"(msr));
}
extern void syscall_entry(void);

void syscall_init(void) {
    wrmsr(0xC0000081, ((u64)0x08 << 32) | ((u64)0x10 << 48));
    wrmsr(0xC0000082, (u64)syscall_entry);
    wrmsr(0xC0000084, 0);
    u32 lo, hi;
    __asm__ volatile("rdmsr":"=a"(lo), "=d"(hi):"c"(0xC0000080));
    u64 e = ((u64)hi << 32) | lo;
    e |= 1;
    wrmsr(0xC0000080, e);
    log_ok("Syscall interface initialized");
}

void syscall_set_kernel_rsp(u64 rsp) { (void)rsp; }

/* Drop one reference to an FD slot's backing object. */
static void fd_release(proc_t *p, int fd) {
    if (fd < 0 || fd >= MAX_FD || !p->fds[fd].used) return;
    if (p->fds[fd].pipe) {
        pipe_t *pp = (pipe_t *)p->fds[fd].pipe;
        if (p->fds[fd].type == QNU_FD_PIPE_R) pp->readers--;
        else if (p->fds[fd].type == QNU_FD_PIPE_W) pp->writers--;
        if (pp->readers <= 0 && pp->writers <= 0) kfree(pp);
    }
    if (p->fds[fd].node) vfs_node_put(p->fds[fd].node);
    p->fds[fd].used = false;
    p->fds[fd].node = NULL;
    p->fds[fd].pipe = NULL;
    p->fds[fd].off = 0;
}

static int fd_alloc_file(proc_t *p, vfs_node_t *n, int open_flags) {
    for (int i = 3; i < MAX_FD; i++) {
        if (!p->fds[i].used) {
            p->fds[i].used = true;
            p->fds[i].type = QNU_FD_FILE;
            p->fds[i].node = n;
            p->fds[i].off = 0;
            p->fds[i].pipe = NULL;
            p->fds[i].open_flags = open_flags & 3;
            vfs_node_get(n);
            return i;
        }
    }
    return -1;
}

/* Permission check for open(): accmode 0=RDONLY 1=WRONLY 2=RDWR.
 * Root bypasses; otherwise owner/group/other class by uid/gid match.
 * Returns 0 or -13 (EACCES). */
static int inode_permission(proc_t *cur, vfs_node_t *node, int accmode) {
    if (!cur || cur->uid == 0) return 0;
    u32 mode = node->mode ? node->mode : 0100644;
    u32 bits;
    if (cur->uid == node->uid) bits = (mode >> 6) & 7;
    else if (cur->gid == node->gid) bits = (mode >> 3) & 7;
    else bits = mode & 7;
    if ((accmode == 0 || accmode == 2) && !(bits & 4)) return -13;
    if ((accmode == 1 || accmode == 2) && !(bits & 2)) return -13;
    return 0;
}

static int fd_alloc_pipe(proc_t *p, pipe_t *pipe, int type) {
    for (int i = 3; i < MAX_FD; i++) {
        if (!p->fds[i].used) {
            p->fds[i].used = true;
            p->fds[i].type = type;
            p->fds[i].node = NULL;
            p->fds[i].off = 0;
            p->fds[i].pipe = pipe;
            p->fds[i].open_flags = (type == QNU_FD_PIPE_W) ? 1 : 0;
            return i;
        }
    }
    return -1;
}

static int is_dev(vfs_node_t *n, const char *name) {
    if (!n) return 0;
    int i = 0;
    while (name[i] && n->name[i]) {
        if (name[i] != n->name[i]) return 0;
        i++;
    }
    return name[i] == 0 && n->name[i] == 0;
}

/* ---- extended POSIX-ish ABI helpers ---- */
typedef struct {
    u64 dev, ino, nlink;
    u32 mode, uid, gid, pad;
    u64 rdev;
    i64 size, blksize, blocks;
    i64 atime, mtime, ctime;
    i64 unused[3];
} qnu_stat_t;

typedef struct { i64 tv_sec, tv_nsec; } qnu_timespec_t;
typedef struct { int fd; short events, revents; } qnu_pollfd_t;

#define QNU_S_IFLNK 0120000
#define QNU_S_IFDIR 0040000
#define QNU_S_IFREG 0100000
#define QNU_S_IFCHR 0020000
#define MSR_FS_BASE 0xC0000100
#define MSR_GS_BASE 0xC0000101

extern u64 pit_get_ticks(void);

static inline u64 qnu_rdmsr(u32 msr) {
    u32 lo, hi; __asm__ volatile("rdmsr":"=a"(lo),"=d"(hi):"c"(msr));
    return ((u64)hi << 32) | lo;
}
static inline void qnu_wrmsr(u32 msr, u64 v) {
    u32 lo = (u32)v, hi = (u32)(v >> 32);
    __asm__ volatile("wrmsr"::"a"(lo),"d"(hi),"c"(msr));
}

static void fill_stat(vfs_node_t *nd, qnu_stat_t *st, proc_t *cur) {
    __builtin_memset(st, 0, sizeof(*st));
    st->dev = 1;
    st->ino = (u64)(uptr)nd;
    st->nlink = 1;
    u32 type_bits = (nd->type == VFS_SYMLINK) ? QNU_S_IFLNK :
                    (nd->type == VFS_DIR) ? QNU_S_IFDIR :
                    (nd->flags & VFS_DEV) ? QNU_S_IFCHR : QNU_S_IFREG;
    st->mode = type_bits | (nd->mode ? (nd->mode & 07777) : 0777);
    st->uid = nd->uid;
    st->gid = nd->gid;
    (void)cur;
    st->size = (i64)nd->size;
    st->blksize = 512;
    st->blocks = (i64)((nd->size + 511) / 512);
}

/* Copy a user path verbatim (no cwd join) — for symlink targets,
 * which are stored exactly as given. */
static int user_path_raw(u64 uptr, char *out, u64 max) {
    if (!uptr || !user_range_ok((void *)(uptr), 256)) return -14;
    qnu_stac();
    u64 i = 0;
    for (; i < max - 1 && ((const char *)uptr)[i]; i++) out[i] = ((const char *)uptr)[i];
    qnu_clac();
    out[i] = 0;
    return 0;
}

static int user_path(proc_t *cur, u64 uptr, char *out, u64 max) {
    if (!uptr || !user_range_ok((void *)(uptr), 256)) return -14;
    qnu_stac();
    u64 i = 0;
    for (; i < max - 1 && ((const char *)uptr)[i]; i++) out[i] = ((const char *)uptr)[i];
    qnu_clac();
    out[i] = 0;
    if (out[0] == '/') return 0;
    char tmp[256];
    u64 j = 0;
    const char *cwd = cur ? cur->cwd : "/";
    for (; cwd[j] && j < 200; j++) tmp[j] = cwd[j];
    if (j > 1 && tmp[j - 1] != '/') tmp[j++] = '/';
    for (u64 k = 0; out[k] && j < 250; k++) tmp[j++] = out[k];
    tmp[j] = 0;
    for (i = 0; i < max && tmp[i]; i++) out[i] = tmp[i];
    out[i] = 0;
    return 0;
}

static void clock_now(qnu_timespec_t *ts) {
    u64 t = pit_get_ticks();
    ts->tv_sec = 1766000000ULL + (i64)(t / 100);
    ts->tv_nsec = (i64)((t % 100) * 10000000ULL);
}

static bool fd_ready(proc_t *cur, int fd, bool write) {
    if (fd == 1 || fd == 2) return write;
    if (fd < 0 || fd >= MAX_FD || !cur->fds[fd].used) return false;
    if (cur->fds[fd].type == QNU_FD_FILE) {
        vfs_node_t *node = cur->fds[fd].node;
        if (!node) return false;
        if (write) return true;
        return node->type == VFS_DIR || cur->fds[fd].off < node->size;
    }
    if (cur->fds[fd].type == QNU_FD_PIPE_R) {
        pipe_t *p = (pipe_t *)cur->fds[fd].pipe;
        return !write && p && p->count > 0;
    }
    if (cur->fds[fd].type == QNU_FD_PIPE_W) {
        pipe_t *p = (pipe_t *)cur->fds[fd].pipe;
        return write && p && p->count < PIPE_BUF;
    }
    return false;
}

static void free_user_argv(char **argv) {
    if (!argv) return;
    for (int i = 0; argv[i]; i++) kfree(argv[i]);
}

/* Copy a user char** into bounded kernel allocations while the
 * caller's address space is still loaded (proc_exec switches CR3
 * before reading strings, so user pointers must not be passed on). */
static int copy_user_argv(u64 arr, char **out, int max) {
    int count = 0;
    out[0] = NULL;
    if (!arr) return 0;
    for (int i = 0; i < max; i++) {
        u64 uptr = 0;
        if (copy_from_user(&uptr, (void *)(arr + (u64)i * 8), 8)) {
            free_user_argv(out);
            return -14;
        }
        if (!uptr) break;
        char *buf = (char *)kmalloc(256);
        if (!buf) { free_user_argv(out); return -12; }
        int j = 0;
        for (; j < 255; j++) {
            if (!user_range_ok((void *)(uptr + (u64)j), 1)) {
                kfree(buf); free_user_argv(out); return -14;
            }
            buf[j] = *(const char *)(uptr + (u64)j);
            if (buf[j] == 0) break;
        }
        if (j == 255) { kfree(buf); free_user_argv(out); return -7; }
        out[count++] = buf;
        out[count] = NULL;
    }
    return count;
}

i64 syscall_dispatch(u64 n, u64 a1, u64 a2, u64 a3, u64 a4, u64 a5) {
    proc_t *cur = proc_current();
    proc_check_signals((void *)sched_current_rsp());

    switch (n) {
        case 0: { /* read */
            u64 fd = a1; char *buf = (char *)a2; u64 len = a3;
            if (len > 0 && !user_range_write_ok(buf, len)) return -14;
            if (fd >= MAX_FD || !cur->fds[fd].used) return -1;
            if (cur->fds[fd].type == QNU_FD_FILE && cur->fds[fd].open_flags == 1)
                return -9; /* EBADF: fd opened write-only */
            if (cur->fds[fd].type == QNU_FD_FILE) {
                vfs_node_t *node = cur->fds[fd].node;
                if (node && (node->flags & VFS_DEV) && is_dev(node, "null")) return 0;
                if (node && (node->flags & VFS_DEV) && is_dev(node, "zero")) {
                    for (u64 i = 0; i < len; i++) buf[i] = 0;
                    return (i64)len;
                }
                if (node && (node->flags & VFS_DEV) &&
                    (is_dev(node, "console") || is_dev(node, "tty"))) {
                    /* Blocking TTY read (canonical/raw per tty flags). */
                    if (len == 0) return 0;
                    for (;;) {
                        int n = tty_read(buf, (u32)len);
                        if (n > 0) return n;
                        __asm__ volatile("sti; hlt; cli" ::: "memory");
                    }
                }
                int r = vfs_read(node, cur->fds[fd].off, buf, len);
                if (r > 0) cur->fds[fd].off += r;
                return r;
            }
            if (cur->fds[fd].type == QNU_FD_PIPE_R) {
                pipe_t *p = (pipe_t *)cur->fds[fd].pipe;
                u64 i = 0;
                while (i < len && p->count > 0) {
                    buf[i++] = (char)p->buf[p->r];
                    p->r = (p->r + 1) % PIPE_BUF;
                    p->count--;
                }
                return (i64)i;
            }
            return -1;
        }
        case 1: { /* write */
            u64 fd = a1; const char *buf = (const char *)a2; u64 len = a3;
            if (len > 0 && !user_range_ok(buf, len)) return -14;
            if (fd >= MAX_FD || !cur->fds[fd].used) return -1;
            if (cur->fds[fd].type == QNU_FD_FILE && cur->fds[fd].open_flags == 0)
                return -9; /* EBADF: fd opened read-only */
            if (cur->fds[fd].type == QNU_FD_FILE) {
                vfs_node_t *node = cur->fds[fd].node;
                if (node && (node->flags & VFS_DEV) &&
                    (is_dev(node, "null") || is_dev(node, "zero"))) return (i64)len;
                if (node && (node->flags & VFS_DEV) &&
                    (is_dev(node, "console") || is_dev(node, "tty"))) {
                    for (u64 i = 0; i < len; i++) { char c[2] = {buf[i], 0}; log_write(c); }
                    return (i64)len;
                }
                int r = vfs_write(node, cur->fds[fd].off, buf, len);
                if (r > 0) cur->fds[fd].off += (u64)r;
                return r;
            }
            if (cur->fds[fd].type == QNU_FD_PIPE_W) {
                pipe_t *p = (pipe_t *)cur->fds[fd].pipe;
                u64 i = 0;
                while (i < len && p->count < PIPE_BUF) {
                    p->buf[p->w] = (u8)buf[i++];
                    p->w = (p->w + 1) % PIPE_BUF;
                    p->count++;
                }
                return (i64)i;
            }
            return -1;
        }
        case 2: { /* open */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            vfs_node_t *node = vfs_lookup(path);
            bool created = false;
            if (!node && (a2 & 64)) {
                node = vfs_create(path, VFS_FILE);
                created = node != NULL;
            }
            if (!node) return -1;
            if (created && cur) { node->uid = cur->uid; node->gid = cur->gid; }
            int accmode = (int)(a2 & 3);
            int prm = inode_permission(cur, node, accmode);
            if (prm) return prm;
            return fd_alloc_file(cur, node, accmode);
        }

        case 3: { /* close */
            fd_release(cur, (int)a1);
            return 0;
        }
        case 5: { /* fstat */
            if (a1 >= MAX_FD || !cur->fds[a1].used) return -9;
            qnu_stat_t st;
            fill_stat(cur->fds[a1].node ? cur->fds[a1].node : vfs_lookup("/"), &st, cur);
            if (copy_to_user((void *)a2, &st, sizeof(st))) return -14;
            return 0;
        }
        case 13: return proc_rt_sigaction((int)a1, a2, a3, a4);
        case 15: return proc_rt_sigreturn();
        case 16: { /* ioctl */
            int fd = (int)a1; u64 req = a2;
            if (fd < 0 || fd >= MAX_FD || !cur->fds[fd].used) return -9;
            if (req == 0x5413) { /* TIOCGWINSZ */
                struct { u16 row, col, xp, yp; } w = {24, 80, 0, 0};
                if (copy_to_user((void *)a3, &w, sizeof(w))) return -14;
                return 0;
            }
            if (req == 0x541B) { /* FIONREAD */
                u32 count = 0;
                if (cur->fds[fd].type == QNU_FD_FILE && cur->fds[fd].node)
                    count = (u32)(cur->fds[fd].node->size > cur->fds[fd].off ?
                                  cur->fds[fd].node->size - cur->fds[fd].off : 0);
                else if (cur->fds[fd].type == QNU_FD_PIPE_R) {
                    pipe_t *p = (pipe_t *)cur->fds[fd].pipe;
                    count = p ? p->count : 0;
                }
                if (copy_to_user((void *)a3, &count, sizeof(count))) return -14;
                return 0;
            }
            return -25; /* ENOTTY */
        }
        case 22: { /* pipe */
            int *pfd = (int *)a1;
            if (!user_range_ok(pfd, sizeof(int) * 2)) return -14;
            pipe_t *p = (pipe_t *)kmalloc(sizeof(pipe_t));
            if (!p) return -12;
            p->r = p->w = p->count = 0;
            p->readers = 1; p->writers = 1;
            int r = fd_alloc_pipe(cur, p, QNU_FD_PIPE_R);
            int w = fd_alloc_pipe(cur, p, QNU_FD_PIPE_W);
            if (r < 0 || w < 0) {
                if (r >= 0) cur->fds[r].used = false;
                if (w >= 0) cur->fds[w].used = false;
                kfree(p);
                return -1;
            }
            pfd[0] = r; pfd[1] = w;
            return 0;
        }
        case 32: { /* dup */
            int old = (int)a1;
            if (old < 0 || old >= MAX_FD || !cur->fds[old].used) return -1;
            for (int i = 3; i < MAX_FD; i++) /* never reuse stdin/stdout/stderr */
                if (!cur->fds[i].used) { cur->fds[i] = cur->fds[old]; return i; }
            return -1;
        }
        case 33: { /* dup2 */
            int old = (int)a1, neu = (int)a2;
            if (old < 0 || old >= MAX_FD || !cur->fds[old].used ||
                neu < 0 || neu >= MAX_FD) return -1;
            if (old == neu) return neu;
            cur->fds[neu] = cur->fds[old];
            return neu;
        }
        case 12: { /* brk - supports both growth and shrink, keeps exact value */
            if (!cur || cur->pid <= 0) return -1;
            u64 old = cur->brk;
            if (a1 == 0) return (i64)old;
            u64 newbrk = a1;
            if (newbrk < cur->brk_base) return (i64)old;
            u64 hhdm = boot_info_get()->hhdm_offset;
            u64 old_top = (old + 0xFFF) & ~0xFFFULL;
            u64 new_top = (newbrk + 0xFFF) & ~0xFFFULL;
            if (new_top > old_top) {
                for (u64 va = old_top; va < new_top; va += 0x1000) {
                    void *pg = pmm_alloc_page();
                    if (!pg) return (i64)cur->brk;
                    vmm_map_to((u64 *)(cur->cr3 + hhdm), va, (u64)pg - hhdm,
                               vmm_pte_flags(VM_READ | VM_WRITE | VM_USER));
                }
            } else if (new_top < old_top) {
                vmm_unmap(cur->cr3, new_top, (old_top - new_top) / 0x1000);
            }
            cur->brk = newbrk;
            return (i64)newbrk;
        }
        case 39: return cur ? cur->pid : 1;
        case 57: /* fork */
            if (!cur || cur->pid <= 0) return -38;
            return proc_fork();
        case 59: { /* execve */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            char *kargv[32], *kenv[32];
            int na = copy_user_argv(a2, kargv, 31);
            if (na < 0) return na;
            int ne = copy_user_argv(a3, kenv, 31);
            if (ne < 0) { free_user_argv(kargv); return ne; }
            /* Ring-3 callers get POSIX replace semantics; the pid-0
             * kernel/shell path keeps spawn-new behaviour. */
            i64 r = (cur && cur->pid > 0)
                ? proc_exec_replace(path, (char *const *)kargv, (char *const *)kenv)
                : proc_exec(path, (char *const *)kargv, (char *const *)kenv);
            free_user_argv(kargv);
            free_user_argv(kenv);
            return r;
        }
        case 60: /* exit */
            proc_exit((int)a1);
            sched_request_switch();
            return 0;
        case 61: /* wait4 */
            return proc_wait4((int)a1, (int *)a2, (int)a3);
        case 62: return proc_kill((int)a1, (int)a2);
        case 63: { /* uname */
            struct { char sysname[65], nodename[65], release[65], version[65], machine[65]; } *u = (void *)a1;
            if (!user_range_ok(u, sizeof(*u))) return -14;
            const char *sn = "QNU", *nn = "qnu", *rl = "0.1";
            const char *ver = "QNU 0.1", *ma = "x86_64";
            for (int i = 0; i < 65; i++) {
                u->sysname[i] = 0; u->nodename[i] = 0; u->release[i] = 0;
                u->version[i] = 0; u->machine[i] = 0;
            }
            for (int i = 0; sn[i] && i < 64; i++) u->sysname[i] = sn[i];
            for (int i = 0; nn[i] && i < 64; i++) u->nodename[i] = nn[i];
            for (int i = 0; rl[i] && i < 64; i++) u->release[i] = rl[i];
            for (int i = 0; ver[i] && i < 64; i++) u->version[i] = ver[i];
            for (int i = 0; ma[i] && i < 64; i++) u->machine[i] = ma[i];
            return 0;
        }
        case 79: { /* getcwd - returns the number of bytes written */
            char *buf = (char *)a1; u64 len = a2;
            if (len > 0 && !user_range_write_ok(buf, len)) return -14;
            int i = 0;
            while (cur->cwd[i] && (u64)i + 1 < len) { buf[i] = cur->cwd[i]; i++; }
            buf[i] = 0;
            return (i64)i;
        }
        case 80: { /* chdir */
            const char *p = (const char *)a1;
            if (!user_range_ok(p, 1)) return -14;
            vfs_node_t *node = vfs_lookup(p);
            if (!node || node->type != VFS_DIR) return -1;
            for (int i = 0; i < 127 && p[i]; i++) cur->cwd[i] = p[i];
            cur->cwd[127] = 0;
            return 0;
        }
        case 76: { /* unlink */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            vfs_node_t *node = vfs_lookup_nofollow(path);
            if (!node) return -2;
            if (node->type == VFS_DIR) return -21; /* EISDIR: use rmdir */
            return vfs_remove(path) == 0 ? 0 : -1;
        }
        case 77: { /* ftruncate */
            int fd = (int)a1;
            if (fd < 0 || fd >= MAX_FD || !cur->fds[fd].used ||
                cur->fds[fd].type != QNU_FD_FILE || !cur->fds[fd].node) return -9;
            vfs_node_t *node = cur->fds[fd].node;
            if (a2 > node->cap) return -22; /* cannot grow past allocation */
            node->size = a2;
            return 0;
        }
        case 82: { /* rename */
            char src[256], dst[256];
            int pr = user_path(cur, a1, src, sizeof(src));
            if (pr) return pr;
            pr = user_path(cur, a2, dst, sizeof(dst));
            if (pr) return pr;
            if (!vfs_lookup(src)) return -2;
            return vfs_rename(src, dst) == 0 ? 0 : -1;
        }
        case 83: { /* mkdir */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            if (vfs_lookup(path)) return -17; /* EEXIST */
            return vfs_mkdir(path) ? 0 : -12;
        }
        case 84: { /* rmdir */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            vfs_node_t *node = vfs_lookup(path);
            if (!node) return -2;
            if (node->type != VFS_DIR) return -20; /* ENOTDIR */
            if (node->children) return -39; /* ENOTEMPTY */
            return vfs_remove(path) == 0 ? 0 : -1;
        }
        case 9: { /* mmap (anonymous or file-backed copy) */
            u64 addr = a1, len = a2, prot = a3 & 7, flags = a4;
            if (len == 0 || (len & 0xFFF)) return -22;
            u64 pages = len / 4096;
            bool fixed = (flags & 0x10) != 0;
            bool anon = (flags & 0x20) || (i64)a5 == -1;
            u64 base = fixed ? addr : (addr ? addr : vmm_find_free(cur->cr3, pages, 0));
            if (!base || base >= 0x0000800000000000ULL) return -12;
            if (vmm_map_anon(cur->cr3, base, pages, prot)) return -12;
            if (!anon && (i64)a5 >= 0 && (i64)a5 < MAX_FD && cur->fds[a5].used) {
                vfs_node_t *nd = cur->fds[a5].node;
                if (nd) {
                    u64 avail = nd->size > 0 ? nd->size : 0;
                    u64 n = len < avail ? len : avail;
                    for (u64 i = 0; i < n; i++) ((u8 *)base)[i] = nd->data[i];
                }
            }
            return (i64)base;
        }
        case 10: { /* mprotect */
            u64 addr = a1, len = a2, prot = a3 & 7;
            if (len == 0 || (len & 0xFFF)) return -22;
            return vmm_protect(cur->cr3, addr, len / 4096, prot);
        }
        case 11: { /* munmap */
            u64 addr = a1, len = a2;
            if (len == 0 || (len & 0xFFF)) return -22;
            return vmm_unmap(cur->cr3, addr, len / 4096);
        }
        case 102: return cur ? cur->uid : 0;
        case 104: return cur ? cur->gid : 0;
        case 88: { /* symlink */
            char target[256], linkpath[256];
            if (user_path_raw(a1, target, sizeof(target))) return -14;
            int pr = user_path(cur, a2, linkpath, sizeof(linkpath));
            if (pr) return pr;
            if (vfs_lookup_nofollow(linkpath)) return -17; /* EEXIST */
            return vfs_symlink(target, linkpath) == 0 ? 0 : -1;
        }
        case 89: { /* readlink */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            vfs_node_t *node = vfs_lookup_nofollow(path);
            if (!node) return -2;
            if (node->type != VFS_SYMLINK) return -22;
            u64 len = node->size < a3 ? node->size : a3;
            if (copy_to_user((void *)a2, node->data, len)) return -14;
            return (i64)len;
        }
        case 90: { /* chmod */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            vfs_node_t *node = vfs_lookup(path);
            if (!node) return -2;
            if (!cur || (cur->uid != 0 && cur->uid != node->uid)) return -1; /* EPERM */
            node->mode = (node->mode & 0170000) | ((u32)a2 & 07777);
            return 0;
        }
        case 105: /* setuid: only root may change uid (to any), others only keep theirs */
            if (!cur) return -1;
            if (cur->uid != 0 && (u32)a1 != cur->uid) return -1;
            cur->uid = (u32)a1;
            return 0;
        case 106: /* setgid */
            if (!cur) return -1;
            if (cur->uid != 0 && (u32)a1 != cur->gid) return -1;
            cur->gid = (u32)a1;
            return 0;
        case 107: return cur ? cur->uid : 0;
        case 108: return cur ? cur->gid : 0;
        case 110: return cur ? cur->ppid : 0;
        case 158: { /* arch_prctl */
            u64 code = a1, v;
            if (code == 0x1002) { qnu_wrmsr(MSR_FS_BASE, a2); if (cur) cur->fs_base = a2; return 0; }
            if (code == 0x1003) { v = qnu_rdmsr(MSR_FS_BASE); return copy_to_user((void *)a2, &v, 8) ? -14 : 0; }
            if (code == 0x1001) { qnu_wrmsr(MSR_GS_BASE, a2); if (cur) cur->gs_base = a2; return 0; }
            if (code == 0x1004) { v = qnu_rdmsr(MSR_GS_BASE); return copy_to_user((void *)a2, &v, 8) ? -14 : 0; }
            return -22;
        }
        case 217: { /* getdents64 */
            int fd = (int)a1;
            if (a3 > 0 && !user_range_ok((void *)a2, a3)) return -14;
            struct { u64 d_ino; i64 d_off; unsigned short d_reclen;
                     unsigned char d_type; char d_name[]; } *dent;
            if (fd < 0 || fd >= MAX_FD || !cur->fds[fd].used ||
                cur->fds[fd].type != QNU_FD_FILE) return -1;
            vfs_node_t *dir = cur->fds[fd].node;
            if (!dir || dir->type != VFS_DIR) return -1;
            char name[64]; u32 type = 0; u32 idx = (u32)cur->fds[fd].off;
            int r = vfs_readdir(dir, idx, name, 64, &type);
            if (r <= 0) return 0;
            int namelen = 0;
            while (name[namelen]) namelen++;
            int reclen = 8 + 8 + 2 + 1 + namelen + 1;
            reclen = (reclen + 7) & ~7;
            if ((u64)reclen > a3) return -1;
            dent = (void *)a2;
            dent->d_ino = idx + 1;
            dent->d_off = idx + 1;
            dent->d_reclen = (unsigned short)reclen;
            dent->d_type = (unsigned char)(type == VFS_DIR ? 4 : 8);
            for (int i = 0; i <= namelen; i++) dent->d_name[i] = name[i];
            cur->fds[fd].off++;
            return reclen;
        }
        case 228: { /* clock_gettime */
            qnu_timespec_t ts;
            clock_now(&ts);
            return copy_to_user((void *)a2, &ts, sizeof(ts)) ? -14 : 0;
        }
        case 231: /* exit_group */
            proc_exit((int)a1);
            sched_request_switch();
            return 0;
        case 6: { /* lstat */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            vfs_node_t *nd = vfs_lookup_nofollow(path);
            if (!nd) return -2;
            qnu_stat_t st; fill_stat(nd, &st, cur);
            return copy_to_user((void *)a2, &st, sizeof(st)) ? -14 : 0;
        }
        case 4: { /* stat */
            char path[256];
            int pr = user_path(cur, a1, path, sizeof(path));
            if (pr) return pr;
            vfs_node_t *nd = vfs_lookup(path);
            if (!nd) return -2;
            qnu_stat_t st; fill_stat(nd, &st, cur);
            return copy_to_user((void *)a2, &st, sizeof(st)) ? -14 : 0;
        }
        case 262: { /* newfstatat */
            char path[256];
            if (a2) {
                int pr = user_path(cur, a2, path, sizeof(path));
                if (pr) return pr;
            } else path[0] = 0;
            vfs_node_t *nd = path[0] ? vfs_lookup(path) : NULL;
            if (!nd && (a4 & 0x1000) && (i64)a1 >= 0 && (i64)a1 < MAX_FD)
                nd = cur->fds[a1].node; /* AT_EMPTY_PATH */
            if (!nd) return -2;
            qnu_stat_t st; fill_stat(nd, &st, cur);
            return copy_to_user((void *)a3, &st, sizeof(st)) ? -14 : 0;
        }
        case 8: { /* lseek */
            int fd = (int)a1;
            if (fd < 0 || fd >= MAX_FD || !cur->fds[fd].used) return -9;
            i64 off = (i64)a2;
            u64 base = 0;
            if (a3 == 1) base = cur->fds[fd].off;
            else if (a3 == 2) base = cur->fds[fd].node ? cur->fds[fd].node->size : 0;
            else if (a3 != 0) return -22;
            i64 next = (i64)base + off;
            if (next < 0) return -22;
            cur->fds[fd].off = (u64)next;
            return next;
        }
        case 14: { /* rt_sigprocmask */
            u64 old = cur ? cur->sigmask : 0;
            if (a3 && copy_to_user((void *)a3, &old, sizeof(old))) return -14;
            if (a2) {
                u64 set;
                if (copy_from_user(&set, (void *)a2, sizeof(set))) return -14;
                if (a1 == 0) cur->sigmask |= set;
                else if (a1 == 1) cur->sigmask &= ~set;
                else if (a1 == 2) cur->sigmask = set;
                else return -22;
            }
            return 0;
        }
        case 24: sched_yield(); return 0;
        case 35: { /* nanosleep */
            qnu_timespec_t ts;
            if (copy_from_user(&ts, (void *)a1, sizeof(ts))) return -14;
            if (ts.tv_sec < 0 || ts.tv_nsec < 0) return -22;
            u64 ms = (u64)ts.tv_sec * 1000 + (u64)ts.tv_nsec / 1000000;
            if (ms) sched_sleep(ms);
            return 0;
        }
        case 23: { /* select */
            int nfds = (int)a1;
            u64 *rf = (u64 *)a2, *wf = (u64 *)a3, *ef = (u64 *)a4;
            if (nfds < 0 || nfds > 1024) return -22;
            if (rf && !user_range_write_ok(rf, 128)) return -14;
            if (wf && !user_range_write_ok(wf, 128)) return -14;
            if (ef && !user_range_write_ok(ef, 128)) return -14;
            int ready = 0;
            qnu_stac();
            for (int fd = 0; fd < nfds; fd++) {
                if (rf && (rf[fd / 64] & (1ULL << (fd % 64)))) {
                    if (fd_ready(cur, fd, false)) ready++;
                    else rf[fd / 64] &= ~(1ULL << (fd % 64));
                }
                if (wf && (wf[fd / 64] & (1ULL << (fd % 64)))) {
                    if (fd_ready(cur, fd, true)) ready++;
                    else wf[fd / 64] &= ~(1ULL << (fd % 64));
                }
                if (ef) ef[fd / 64] &= ~(1ULL << (fd % 64));
            }
            qnu_clac();
            if (ready == 0 && a5) {
                struct { i64 tv_sec, tv_usec; } tv;
                if (copy_from_user(&tv, (void *)a5, sizeof(tv)) == 0) {
                    u64 ms = (u64)tv.tv_sec * 1000 + (u64)tv.tv_usec / 1000;
                    if (ms) sched_sleep(ms);
                }
            }
            return ready;
        }
        case 7: { /* poll */
            qnu_pollfd_t *fds = (qnu_pollfd_t *)a1;
            u64 nfds = a2;
            int timeout = (int)a3;
            if (!user_range_write_ok(fds, nfds * sizeof(*fds))) return -14;
            int ready = 0;
            for (u64 pass = 0; pass < 2; pass++) {
                ready = 0;
                qnu_stac();
                for (u64 i = 0; i < nfds; i++) {
                    qnu_pollfd_t *p = &fds[i];
                    p->revents = 0;
                    if (p->fd < 0) continue;
                    if ((p->events & 1) && fd_ready(cur, p->fd, false)) p->revents |= 1;
                    if ((p->events & 4) && fd_ready(cur, p->fd, true)) p->revents |= 4;
                    if (p->revents) ready++;
                }
                qnu_clac();
                if (ready || timeout <= 0 || pass == 1) break;
                sched_sleep((u64)timeout);
            }
            return ready;
        }
        case 41: case 42: case 43: case 44: case 45: case 46:
        case 47: case 48: case 49: case 50: case 51: case 52:
            return -97; /* EAFNOSUPPORT: no network syscall ABI wiring yet */
        case 53: { /* socketpair(AF_UNIX, SOCK_STREAM) -> pipe pair */
            if (a1 != 1 || a2 != 1) return -97;
            int *pfd = (int *)a3;
            if (!user_range_write_ok(pfd, sizeof(int) * 2)) return -14;
            pipe_t *p = (pipe_t *)kmalloc(sizeof(pipe_t));
            if (!p) return -12;
            p->r = p->w = p->count = 0;
            p->readers = 1; p->writers = 1;
            int r = fd_alloc_pipe(cur, p, QNU_FD_PIPE_R);
            int w = fd_alloc_pipe(cur, p, QNU_FD_PIPE_W);
            if (r < 0 || w < 0) return -1;
            qnu_stac(); pfd[0] = r; pfd[1] = w; qnu_clac();
            return 0;
        }
        case 95: { /* umask */
            u32 old = cur ? cur->umask : 022;
            if (cur) cur->umask = (u32)a1 & 0777;
            return old;
        }
        case 127: { /* rt_sigpending */
            u64 pending = cur ? cur->pending_sigs & ~cur->sigmask : 0;
            return copy_to_user((void *)a1, &pending, sizeof(pending)) ? -14 : 0;
        }
        case 157: { /* prctl - PR_SET_NAME */
            if (a1 == 15 && cur) {
                if (!user_range_ok((void *)a2, 16)) return -14;
                qnu_stac();
                for (int i = 0; i < 31 && ((char *)a2)[i]; i++) cur->name[i] = ((char *)a2)[i];
                cur->name[31] = 0;
                qnu_clac();
                return 0;
            }
            return -22;
        }
        case 186: return cur ? cur->pid : 1; /* gettid */
        case 202: { /* futex (WAIT/WAKE) */
            u64 addr = a1;
            if (!user_range_ok((void *)addr, sizeof(u32))) return -14;
            if (a2 == 1) return proc_wake_futex(addr); /* FUTEX_WAKE */
            if (a2 == 0) { /* FUTEX_WAIT */
                u32 observed;
                qnu_stac(); observed = *(u32 *)addr; qnu_clac();
                if (observed != (u32)a3) return -11; /* EAGAIN */
                if (cur) {
                    cur->futex_addr = addr;
                    sched_block_current(0);
                }
                return 0;
            }
            return -22;
        }
        case 218: /* set_tid_address */
            if (cur) cur->clear_child_tid = a1;
            return cur ? cur->pid : 1;
        case 318: { /* getrandom */
            u64 len = a2;
            if (!user_range_write_ok((void *)a1, len)) return -14;
            u64 x = pit_get_ticks() ^ (u64)(uptr)cur;
            qnu_stac();
            for (u64 i = 0; i < len; i++) {
                x ^= x << 13; x ^= x >> 7; x ^= x << 17;
                ((u8 *)a1)[i] = (u8)x;
            }
            qnu_clac();
            return (i64)len;
        }
        default:
            return -38; /* -ENOSYS */
    }
}
