// kernel/core/procfs.c: /proc virtual filesystem entries (append_str, append_u64, write_proc_file).
#include <qnu/procfs.h>
#include <qnu/vfs.h>
#include <qnu/mm.h>
#include <qnu/log.h>
#include <qnu/types.h>

extern u64 pit_get_ticks(void);
extern u32 smp_cpu_count(void);
extern u32 smp_online_cpus(void);

static usize append_str(char *dst, usize pos, usize cap, const char *s) {
    while (*s && pos + 1 < cap) {
        dst[pos++] = *s++;
    }
    dst[pos] = '\0';
    return pos;
}

static usize append_u64(char *dst, usize pos, usize cap, u64 val) {
    char tmp[24];
    usize n = 0;
    if (val == 0) {
        tmp[n++] = '0';
    } else {
        while (val > 0 && n < sizeof(tmp)) {
            tmp[n++] = (char)('0' + (val % 10));
            val /= 10;
        }
    }
    while (n > 0 && pos + 1 < cap) {
        dst[pos++] = tmp[--n];
    }
    dst[pos] = '\0';
    return pos;
}

static void write_proc_file(const char *path, const char *content, usize len) {
    vfs_node_t *n = vfs_lookup(path);
    if (!n) {
        n = vfs_create(path, VFS_FILE);
    }
    if (n) {
        vfs_write(n, 0, content, (u64)len);
    }
}

void procfs_refresh(void) {
    char buf[256];
    usize pos = 0;

    /* /proc/version */
    pos = append_str(buf, pos, sizeof(buf), "QNU version 0.1 (x86_64) freestanding\n");
    write_proc_file("/proc/version", buf, pos);

    /* /proc/cpuinfo */
    pos = 0;
    pos = append_str(buf, pos, sizeof(buf), "arch: x86_64\ncpus_total: ");
    pos = append_u64(buf, pos, sizeof(buf), smp_cpu_count());
    pos = append_str(buf, pos, sizeof(buf), "\ncpus_online: ");
    pos = append_u64(buf, pos, sizeof(buf), smp_online_cpus());
    pos = append_str(buf, pos, sizeof(buf), "\n");
    write_proc_file("/proc/cpuinfo", buf, pos);

    /* /proc/meminfo */
    u64 free_kb = pmm_free_pages() * 4;
    u64 heap_total = 0, heap_used = 0;
    heap_stats(&heap_total, &heap_used);
    pos = 0;
    pos = append_str(buf, pos, sizeof(buf), "MemFree: ");
    pos = append_u64(buf, pos, sizeof(buf), free_kb);
    pos = append_str(buf, pos, sizeof(buf), " kB\nHeapTotal: ");
    pos = append_u64(buf, pos, sizeof(buf), heap_total);
    pos = append_str(buf, pos, sizeof(buf), " B\nHeapUsed: ");
    pos = append_u64(buf, pos, sizeof(buf), heap_used);
    pos = append_str(buf, pos, sizeof(buf), " B\n");
    write_proc_file("/proc/meminfo", buf, pos);

    /* /proc/uptime */
    u64 ticks = pit_get_ticks();
    pos = 0;
    pos = append_u64(buf, pos, sizeof(buf), ticks / 100);
    pos = append_str(buf, pos, sizeof(buf), ".");
    u64 cs = ticks % 100;
    if (cs < 10) pos = append_str(buf, pos, sizeof(buf), "0");
    pos = append_u64(buf, pos, sizeof(buf), cs);
    pos = append_str(buf, pos, sizeof(buf), " s\n");
    write_proc_file("/proc/uptime", buf, pos);
}

void procfs_init(void) {
    vfs_node_t *proc_dir = vfs_lookup("/proc");
    if (!proc_dir) {
        proc_dir = vfs_create("/proc", VFS_DIR);
    }
    if (proc_dir) {
        proc_dir->flags |= VFS_DEV;
    }
    procfs_refresh();
    log_ok("Dynamic procfs initialized");
}
