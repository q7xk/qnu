#ifndef QNU_BUS_H
#define QNU_BUS_H

#include <qnu/types.h>

#define BUS_MAX_BUSES   16
#define BUS_MAX_DEVICES 64

typedef enum {
    BUS_TYPE_PLATFORM = 0,
    BUS_TYPE_PCI      = 1,
    BUS_TYPE_USB      = 2,
    BUS_TYPE_VIRTIO   = 3,
} bus_type_t;

typedef struct bus_device {
    char name[32];
    bus_type_t bus_type;
    u32 vendor_id;
    u32 device_id;
    u32 class_code;
    u64 mmio_base;
    u8 irq;
    bool bound;
} bus_device_t;

typedef struct bus_desc {
    char name[24];
    bus_type_t type;
    i32 (*probe)(void);
} bus_desc_t;

void bus_init(void);
i32 bus_register(const char *name, bus_type_t type, i32 (*probe)(void));
i32 bus_device_register(const char *name, bus_type_t type, u32 vendor_id, u32 device_id, u32 class_code, u64 mmio_base, u8 irq);
const bus_device_t *bus_find_device(u32 vendor_id, u32 device_id);
u32 bus_count(void);
u32 bus_device_count(void);
void bus_dump(void);

#endif
