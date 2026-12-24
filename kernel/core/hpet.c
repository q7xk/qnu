#include <qnu/hpet.h>
#include <qnu/acpi.h>
#include <qnu/boot.h>
#include <qnu/log.h>

#define HPET_REG_CAPS      0x000
#define HPET_REG_CONFIG    0x010
#define HPET_REG_COUNTER   0x0F0

typedef struct {
    u8 address_space;
    u8 bit_width;
    u8 bit_offset;
    u8 access_size;
    u64 address;
} __attribute__((packed)) hpet_gas_t;

typedef struct {
    char signature[4];
    u32 length;
    u8 revision;
    u8 checksum;
    char oemid[6];
    char oem_table_id[8];
    u32 oem_revision;
    u32 creator_id;
    u32 creator_revision;
    u8 hardware_rev_id;
    u8 comparator_count_flags;
    u16 pci_vendor_id;
    hpet_gas_t address;
    u8 hpet_number;
    u16 minimum_tick;
    u8 page_protection;
} __attribute__((packed)) acpi_hpet_t;

static volatile u64 *hpet_base = 0;
static u64 hpet_period_fs = 0;
static u64 hpet_hz = 0;

static inline u64 hpet_read64(u32 reg) {
    return hpet_base[reg / 8];
}

static inline void hpet_write64(u32 reg, u64 val) {
    hpet_base[reg / 8] = val;
}

void hpet_init(void) {
    acpi_hpet_t *tbl = (acpi_hpet_t *)acpi_find_sdt("HPET");
    if (!tbl || tbl->address.address == 0) {
        log_write("[HPET] ACPI table not found\n");
        return;
    }
    u64 hhdm = boot_info_get()->hhdm_offset;
    hpet_base = (volatile u64 *)(tbl->address.address + hhdm);

    u64 caps = hpet_read64(HPET_REG_CAPS);
    hpet_period_fs = caps >> 32;
    if (hpet_period_fs == 0) {
        hpet_base = 0;
        return;
    }
    hpet_hz = 1000000000000000ULL / hpet_period_fs;

    u64 cfg = hpet_read64(HPET_REG_CONFIG);
    cfg |= 1ULL; /* ENABLE_CNF */
    hpet_write64(HPET_REG_CONFIG, cfg);
    log_printf("[HPET] initialized (%lu Hz)\n", hpet_hz);
}

bool hpet_available(void) {
    return hpet_base != 0 && hpet_period_fs != 0;
}

u64 hpet_read_counter(void) {
    if (!hpet_base) return 0;
    return hpet_read64(HPET_REG_COUNTER);
}

u64 hpet_freq_hz(void) {
    return hpet_hz;
}

u64 hpet_nanos(void) {
    if (!hpet_base || hpet_period_fs == 0) return 0;
    u64 ticks = hpet_read_counter();
    return ticks * (hpet_period_fs / 1000000ULL);
}
