// kernel/core/acpi_pm.c: ACPI power management actions (acpi_pm_init, acpi_sleep, acpi_shutdown).
#include <qnu/acpi.h>
#include <qnu/io.h>
#include <qnu/log.h>
#include <qnu/types.h>

typedef struct {
    u8 address_space;
    u8 bit_width;
    u8 bit_offset;
    u8 access_size;
    u64 address;
} __attribute__((packed)) acpi_gas_t;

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
    u32 firmware_ctrl;
    u32 dsdt;
    u8 reserved;
    u8 preferred_pm_profile;
    u16 sci_interrupt;
    u32 smi_command_port;
    u8 acpi_enable;
    u8 acpi_disable;
    u8 s4bios_req;
    u8 pstate_control;
    u32 pm1a_event_block;
    u32 pm1b_event_block;
    u32 pm1a_control_block;
    u32 pm1b_control_block;
    u32 pm2_control_block;
    u32 pm_timer_block;
    u32 gpe0_block;
    u32 gpe1_block;
    u8 pm1_event_length;
    u8 pm1_control_length;
    u8 pm2_control_length;
    u8 pm_timer_length;
    u8 gpe0_length;
    u8 gpe1_length;
    u8 gpe1_base;
    u8 cstate_control;
    u16 worst_c2_latency;
    u16 worst_c3_latency;
    u16 flush_size;
    u16 flush_stride;
    u8 duty_offset;
    u8 duty_width;
    u8 day_alarm;
    u8 month_alarm;
    u8 century;
    u16 boot_arch_flags;
    u8 reserved2;
    u32 flags;
    acpi_gas_t reset_reg;
    u8 reset_value;
} __attribute__((packed)) acpi_fadt_t;

static acpi_fadt_t *fadt = 0;
static u16 pm1a_cnt = 0;
static u16 pm1b_cnt = 0;
static u16 slp_typa = 5;
static u16 slp_typb = 5;

void acpi_pm_init(void) {
    fadt = (acpi_fadt_t *)acpi_find_sdt("FACP");
    if (!fadt) {
        log_write("[ACPI-PM] FADT not found\n");
        return;
    }
    pm1a_cnt = (u16)fadt->pm1a_control_block;
    pm1b_cnt = (u16)fadt->pm1b_control_block;
    if (fadt->smi_command_port && fadt->acpi_enable) {
        outb((u16)fadt->smi_command_port, fadt->acpi_enable);
    }
    log_printf("[ACPI-PM] FADT initialized pm1a=0x%x pm1b=0x%x\n", pm1a_cnt, pm1b_cnt);
}

void acpi_sleep(u8 state) {
    if (!pm1a_cnt) return;
    u16 val_a = (u16)(((state & 7) << 10) | (1 << 13));
    outw(pm1a_cnt, val_a);
    if (pm1b_cnt) {
        u16 val_b = (u16)(((state & 7) << 10) | (1 << 13));
        outw(pm1b_cnt, val_b);
    }
}

void acpi_shutdown(void) {
    log_write("[ACPI-PM] powering off (S5)\n");
    if (pm1a_cnt) {
        outw(pm1a_cnt, (u16)((slp_typa << 10) | (1 << 13)));
    }
    if (pm1b_cnt) {
        outw(pm1b_cnt, (u16)((slp_typb << 10) | (1 << 13)));
    }
    /* QEMU / Bochs fallback */
    outw(0x604, 0x2000);
    outw(0xB004, 0x2000);
    for (;;) { __asm__ volatile("cli; hlt"); }
}

void acpi_reboot(void) {
    log_write("[ACPI-PM] rebooting system\n");
    if (fadt && fadt->reset_reg.address_space == 1 && fadt->reset_reg.address) {
        outb((u16)fadt->reset_reg.address, fadt->reset_value);
    }
    /* 8042 keyboard controller reset fallback */
    outb(0x64, 0xFE);
    for (;;) { __asm__ volatile("cli; hlt"); }
}
