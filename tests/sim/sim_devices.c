#include "sim.h"

#include <stdio.h>

#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/storage/engine/pulse_snapshot.h"
#include "support/file_store.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "targets/metering/stategrid_single/board/board_flash.h"
#include "targets/metering/stategrid_single/board/board_rn8209.h"

static file_store_t eeprom_store;
static file_store_t flash_store;
static int eeprom_write_fault;
static int poweroff_eeprom_active;
static unsigned poweroff_eeprom_pages;
static unsigned poweroff_eeprom_ms;
static unsigned poweroff_snapshot_commits;

void nd_sim_poweroff(int on)
{
    poweroff_eeprom_active = on != 0;
    if (on) {
        poweroff_eeprom_pages = 0u;
        poweroff_eeprom_ms = 0u;
        poweroff_snapshot_commits = 0u;
    }
}

unsigned sim_eeprom_poweroff_pages(void)
{
    return poweroff_eeprom_pages;
}

unsigned sim_eeprom_poweroff_ms(void)
{
    return poweroff_eeprom_ms;
}

unsigned sim_eeprom_poweroff_snapshot_commits(void)
{
    return poweroff_snapshot_commits;
}

static void sim_eeprom_account_write(uint32_t addr, uint16_t len)
{
    if (!poweroff_eeprom_active || len == 0u) {
        return;
    }
    uint32_t first = addr / 0x80u;
    uint32_t last = (addr + (uint32_t)len - 1u) / 0x80u;
    unsigned pages = (unsigned)(last - first + 1u);
    uint32_t record = ND_PULSE_SNAPSHOT_RECORD_BYTES(
        STG_ENERGY_SNAPSHOT_BLOB_BYTES);

    poweroff_eeprom_pages += pages;
    poweroff_eeprom_ms += pages * 5u;
    if (len == ND_PULSE_SNAPSHOT_HEADER_BYTES
        && (addr == STG_ENERGY_SNAPSHOT_OFFSET
            || addr == STG_ENERGY_SNAPSHOT_OFFSET + record)) {
        poweroff_snapshot_commits++;
    }
}

void sim_eeprom_set_write_fault(int fail)
{
    eeprom_write_fault = fail;
}

/* Mid-write power-cut seam (`eeprom cut <n>`): count EEPROM writes across both
 * backends, drop the (n+1)th and keep every later write out, so the on-disk
 * image is exactly what a real power cut would leave. */
static int eeprom_write_cut = -1;
static int eeprom_write_cut_fired;
static unsigned eeprom_write_cut_seen;

void sim_eeprom_set_write_cut(int writes_before_cut)
{
    eeprom_write_cut = writes_before_cut;
    eeprom_write_cut_fired = 0;
    eeprom_write_cut_seen = 0;
}

int sim_eeprom_write_cut_fired(void)
{
    return eeprom_write_cut_fired;
}

static int sim_eeprom_write_allowed(uint32_t addr, uint16_t len)
{
    if (eeprom_write_cut_fired) {
        return 0;
    }
    if (eeprom_write_cut < 0) {
        return 1;
    }
    if (eeprom_write_cut == 0) {
        eeprom_write_cut_fired = 1;
        sim_trace_printf("[sim] eeprom cut after %u writes: drop addr=%u len=%u",
                         eeprom_write_cut_seen, (unsigned)addr, (unsigned)len);
        return 0;
    }
    sim_trace_printf("[sim] eeprom write %u addr=%u len=%u",
                     eeprom_write_cut_seen, (unsigned)addr, (unsigned)len);
    eeprom_write_cut_seen++;
    eeprom_write_cut--;
    return 1;
}

/* board_eeprom.c is replaced in the simulation, but the energy snapshot binds
 * the real nd_eeprom driver in both builds, so the simulation supplies the
 * same device over the file-backed image. */
static int sim_eeprom_bus_write(void *ctx, uint8_t device, uint16_t addr,
                                const uint8_t *buf, uint16_t len)
{
    (void)ctx;
    (void)device;
    if (eeprom_write_fault) {
        return -1;
    }
    if (!sim_eeprom_write_allowed(addr, len)) {
        return -1;
    }
    int result = nd_store_write(file_store_port(&eeprom_store), addr, buf, len);
    if (result == 0) {
        sim_eeprom_account_write(addr, len);
    }
    return result;
}

static int sim_eeprom_bus_read(void *ctx, uint8_t device, uint16_t addr,
                               uint8_t *buf, uint16_t len)
{
    (void)ctx;
    (void)device;
    perf_probe_eeprom_read();
    return nd_store_read(file_store_port(&eeprom_store), addr, buf, len);
}

static void sim_eeprom_bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static nd_eeprom_storage_t sim_eeprom_storage;
static nd_eeprom_t *sim_eeprom;

nd_eeprom_t *board_eeprom(stategrid_board_state_t *state)
{
    (void)state;
    if (sim_eeprom == NULL) {
        static const nd_eeprom_config_t config = {
            .bus = {
                .ctx = NULL,
                .write = sim_eeprom_bus_write,
                .read = sim_eeprom_bus_read,
                .delay_us = sim_eeprom_bus_delay,
            },
            .device_address = 0xA0,
            .page_size = 0x80,
            .size = BOARD_EEPROM_SIZE,
        };

        sim_eeprom = nd_eeprom_init(&sim_eeprom_storage, &config);
    }
    return sim_eeprom;
}

int nd_eeprom_storage_read(stategrid_context_t *instance, uint32_t addr,
                           uint8_t *buf, uint16_t len)
{
    (void)instance;
    return nd_store_read(file_store_port(&eeprom_store), addr, buf, len);
}

int nd_eeprom_storage_write(stategrid_context_t *instance, uint32_t addr,
                            const uint8_t *buf, uint16_t len)
{
    (void)instance;
    if (!sim_eeprom_write_allowed(addr, len)) {
        return -1;
    }
    int result = nd_store_write(file_store_port(&eeprom_store), addr, buf, len);
    if (result == 0) {
        sim_eeprom_account_write(addr, len);
    }
    return result;
}

int nd_storage_read(stategrid_context_t *instance, uint8_t device_name,
                    uint32_t addr, uint8_t *buf, uint16_t len)
{
    (void)instance;
    if (device_name == RES_DEV_EEPROM) {
        return nd_store_read(file_store_port(&eeprom_store), addr, buf, len);
    }
    if (device_name == RES_DEV_FLASH) {
        return nd_store_read(file_store_port(&flash_store), addr, buf, len);
    }
    return -1;
}

int nd_storage_write(stategrid_context_t *instance, uint8_t device_name,
                     uint32_t addr, const uint8_t *buf, uint16_t len)
{
    (void)instance;
    if (device_name == RES_DEV_EEPROM) {
        if (!sim_eeprom_write_allowed(addr, len)) {
            return -1;
        }
        int result = nd_store_write(file_store_port(&eeprom_store), addr, buf, len);
        if (result == 0) {
            sim_eeprom_account_write(addr, len);
        }
        return result;
    }
    if (device_name == RES_DEV_FLASH) {
        return nd_store_write(file_store_port(&flash_store), addr, buf, len);
    }
    return -1;
}

int nd_storage_erase(stategrid_context_t *instance, uint8_t device_name,
                     uint32_t addr)
{
    /* The old sim control stub ignored erase; the image must stay untouched. */
    (void)instance;
    (void)device_name;
    (void)addr;
    return 0;
}

uint32_t nd_storage_size(stategrid_context_t *instance,
                         uint8_t device_name)
{
    (void)instance;
    if (device_name == RES_DEV_EEPROM) {
        return BOARD_EEPROM_SIZE;
    }
    if (device_name == RES_DEV_FLASH) {
        return BOARD_FLASH_SIZE;
    }
    return 0;
}

static uint32_t sim_rn8209_regs[0x80];
static uint8_t sim_rn8209_pending;
static int sim_meter_chip_fault = 1;

void sim_meter_set_chip_fault(int fault)
{
    sim_meter_chip_fault = fault;
}

static int sim_rn8209_bus_write(void *ctx, const uint8_t *buf, uint16_t len,
                                int hold_tx)
{
    uint32_t value = 0;
    uint8_t reg;
    uint16_t i;

    (void)ctx;
    (void)hold_tx;
    if (len == 1 && (buf[0] & 0x80u) == 0u) {
        sim_rn8209_pending = (uint8_t)(buf[0] & 0x7Fu);
        return 0;
    }
    if (len < 2) {
        return -1;
    }
    reg = (uint8_t)(buf[0] & 0x7Fu);
    for (i = 1; i + 1 < len; i++) {
        value = (value << 8) | buf[i];
    }
    sim_rn8209_regs[reg] = value;
    return 0;
}

static int sim_rn8209_bus_read(void *ctx, uint8_t *buf, uint16_t len)
{
    uint16_t payload = (uint16_t)(len - 1u);
    uint32_t value;
    uint8_t sum;
    uint16_t i;

    (void)ctx;
    if (payload == 0u || payload > 4u) {
        return -1;
    }
    value = sim_rn8209_regs[sim_rn8209_pending];
    if (sim_rn8209_pending == 0x7Fu) {
        value = sim_meter_chip_fault ? 0u : 0x00820900u;
    }
    for (i = 0; i < payload; i++) {
        buf[i] = (uint8_t)(value >> (8u * (payload - 1u - i)));
    }
    sum = sim_rn8209_pending;
    for (i = 0; i < payload; i++) {
        sum = (uint8_t)(sum + buf[i]);
    }
    buf[payload] = (uint8_t)~sum;
    return 0;
}

static void sim_rn8209_bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static void sim_rn8209_bus_reset(void *ctx, int power_on)
{
    (void)ctx;
    (void)power_on;
}

static nd_rn8209_storage_t sim_rn8209_storage;
static nd_rn8209_t *sim_rn8209;

static const nd_rn8209_config_t sim_rn8209_config = {
    .bus = {
        .ctx = NULL,
        .write = sim_rn8209_bus_write,
        .read = sim_rn8209_bus_read,
        .delay_us = sim_rn8209_bus_delay,
        .reset = sim_rn8209_bus_reset,
    },
};

nd_rn8209_t *board_rn8209(stategrid_board_state_t *state)
{
    (void)state;
    if (sim_rn8209 == NULL) {
        sim_rn8209_regs[ND_RN8209_SYSCON] = 0x1643u;
        sim_rn8209_regs[ND_RN8209_EMUCON] = 0x0001u;
        sim_rn8209_regs[ND_RN8209_HFCONST] = 0x0DB4u;
        sim_rn8209_regs[ND_RN8209_GPQA] = 0xFFFFu;
        sim_rn8209_regs[ND_RN8209_CIE] = 0x01u;
        /* 75,000,000 / 15000 = 5000, i.e. 50.00 Hz at the object scaler -2,
         * and 15000 fits the 16-bit UFRQ register read. */
        sim_rn8209_regs[ND_RN8209_UFREQ] = 15000u;
        sim_rn8209 = nd_rn8209_init(&sim_rn8209_storage, &sim_rn8209_config);
    }
    return sim_rn8209;
}

int sim_devices_init(void)
{
    if (file_store_open(&eeprom_store, g_sim.eeprom_path, BOARD_EEPROM_SIZE, 0xFF) != 0) {
        fprintf(stderr, "firmware_sim: cannot open EEPROM image %s\n",
                g_sim.eeprom_path);
        return -1;
    }
    if (file_store_open(&flash_store, g_sim.flash_path, BOARD_FLASH_SIZE, 0xFF) != 0) {
        fprintf(stderr, "firmware_sim: cannot open flash image %s\n",
                g_sim.flash_path);
        file_store_close(&eeprom_store);
        return -1;
    }
    return 0;
}

void sim_devices_close(void)
{
    file_store_close(&flash_store);
    file_store_close(&eeprom_store);
}
