#include <qnu/devfs.h>
#include <qnu/vfs.h>
#include <qnu/log.h>

#define DEVFS_MAX 32

static u32 registered_devs = 0;

static void build_dev_path(const char *name, char *out, usize cap) {
    const char *prefix = "/dev/";
    usize pos = 0;
    while (*prefix && pos + 1 < cap) {
        out[pos++] = *prefix++;
    }
    while (*name && pos + 1 < cap) {
        out[pos++] = *name++;
    }
    out[pos] = '\0';
}

i32 devfs_register(const char *name) {
    if (!name || registered_devs >= DEVFS_MAX) return -1;
    char path[128];
    build_dev_path(name, path, sizeof(path));
    vfs_node_t *n = vfs_lookup(path);
    if (!n) {
        n = vfs_create(path, VFS_FILE);
    }
    if (!n) return -1;
    n->flags |= VFS_DEV;
    registered_devs++;
    return 0;
}

u32 devfs_count(void) {
    return registered_devs;
}

void devfs_init(void) {
    vfs_node_t *dir = vfs_lookup("/dev");
    if (!dir) {
        dir = vfs_create("/dev", VFS_DIR);
    }
    if (dir) {
        dir->flags |= VFS_DEV;
    }
    registered_devs = 0;
    (void)devfs_register("null");
    (void)devfs_register("zero");
    (void)devfs_register("console");
    log_printf("[OK] devfs initialized (%u devices)\n", registered_devs);
}
