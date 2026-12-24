#include <qnu/bus.h>
#include <qnu/log.h>

static bus_desc_t buses[BUS_MAX_BUSES];
static u32 n_buses = 0;

static bus_device_t devices[BUS_MAX_DEVICES];
static u32 n_devices = 0;

static void copy_name(char *dst, usize cap, const char *src) {
    usize i = 0;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] && i + 1 < cap) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void bus_init(void) {
    n_buses = 0;
    n_devices = 0;
    (void)bus_register("platform", BUS_TYPE_PLATFORM, 0);
    (void)bus_register("pci", BUS_TYPE_PCI, 0);
    (void)bus_register("usb", BUS_TYPE_USB, 0);
    (void)bus_register("virtio", BUS_TYPE_VIRTIO, 0);
    log_printf("[OK] Bus subsystem initialized (%u buses)\n", n_buses);
}

i32 bus_register(const char *name, bus_type_t type, i32 (*probe)(void)) {
    if (!name || n_buses >= BUS_MAX_BUSES) return -1;
    bus_desc_t *b = &buses[n_buses++];
    copy_name(b->name, sizeof(b->name), name);
    b->type = type;
    b->probe = probe;
    if (probe) {
        (void)probe();
    }
    return 0;
}

i32 bus_device_register(const char *name, bus_type_t type, u32 vendor_id, u32 device_id,
                        u32 class_code, u64 mmio_base, u8 irq) {
    if (!name || n_devices >= BUS_MAX_DEVICES) return -1;
    bus_device_t *d = &devices[n_devices++];
    copy_name(d->name, sizeof(d->name), name);
    d->bus_type = type;
    d->vendor_id = vendor_id;
    d->device_id = device_id;
    d->class_code = class_code;
    d->mmio_base = mmio_base;
    d->irq = irq;
    d->bound = false;
    return 0;
}

const bus_device_t *bus_find_device(u32 vendor_id, u32 device_id) {
    for (u32 i = 0; i < n_devices; i++) {
        if (devices[i].vendor_id == vendor_id && devices[i].device_id == device_id) {
            return &devices[i];
        }
    }
    return 0;
}

u32 bus_count(void) {
    return n_buses;
}

u32 bus_device_count(void) {
    return n_devices;
}

void bus_dump(void) {
    log_printf("[BUS] %u buses, %u devices\n", n_buses, n_devices);
    for (u32 i = 0; i < n_devices; i++) {
        log_printf("  dev %s vid=0x%x did=0x%x class=0x%x irq=%u\n",
                   devices[i].name, devices[i].vendor_id, devices[i].device_id,
                   devices[i].class_code, devices[i].irq);
    }
}
