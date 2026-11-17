#include "sim.h"

#include <stdio.h>
#include <string.h>

#include "nidavellir.h"
#include "infra/kernel/resource_blocks.h"
#include "support/file_store.h"
#include "infra/boards/stategrid_single_phase/board_rn8209.h"

static file_store_t eeprom_store;
static file_store_t flash_store;

extern const struct dev_info_t eeprom_dev;
extern const struct dev_info_t nor_flash_dev;

static int sim_eeprom_initialize(struct instance_t *instance,
                                 const struct dev_info_t *dev)
{
    (void)instance;
    (void)dev;
    return 0;
}

static int sim_eeprom_control(struct instance_t *instance,
                              const struct dev_info_t *dev, uint8_t ctrl,
                              void *ctrl_parameter)
{
    (void)instance;
    (void)dev;
    (void)ctrl;
    (void)ctrl_parameter;
    return 0;
}

static int sim_eeprom_read(struct instance_t *instance,
                           const struct dev_info_t *dev, uint32_t addr,
                           uint16_t len, void *src)
{
    (void)instance;
    if (dev == &eeprom_dev) {
        return nd_store_read(file_store_port(&eeprom_store), addr, src, len);
    }
    return nd_store_read(file_store_port(&flash_store), addr, src, len);
}

static int sim_eeprom_write(struct instance_t *instance,
                            const struct dev_info_t *dev, uint32_t addr,
                            uint16_t len, void *src)
{
    (void)instance;
    if (dev == &eeprom_dev) {
        return nd_store_write(file_store_port(&eeprom_store), addr, src, len);
    }
    return nd_store_write(file_store_port(&flash_store), addr, src, len);
}

static const struct driver_ops_t sim_file_ops = {
    sim_eeprom_initialize,
    sim_eeprom_control,
    sim_eeprom_read,
    sim_eeprom_write,
};

const struct dev_info_t eeprom_dev = {
    DEV_EEPROM,
    1,
    0xFFFF,
    0,
    0,
    NULL,
    &sim_file_ops,
    NULL,
    NULL,
    NULL,
    NULL,
};

const struct dev_info_t nor_flash_dev = {
    DEV_FLASH,
    0,
    0x7FFFFF,
    0,
    0,
    NULL,
    &sim_file_ops,
    NULL,
    NULL,
    NULL,
    NULL,
};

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

nd_rn8209_t *board_rn8209(void)
{
    if (sim_rn8209 == NULL) {
        sim_rn8209_regs[ND_RN8209_SYSCON] = 0x1643u;
        sim_rn8209_regs[ND_RN8209_EMUCON] = 0x0001u;
        sim_rn8209_regs[ND_RN8209_HFCONST] = 0x0DB4u;
        sim_rn8209_regs[ND_RN8209_GPQA] = 0xFFFFu;
        sim_rn8209_regs[ND_RN8209_CIE] = 0x01u;
        sim_rn8209 = nd_rn8209_init(&sim_rn8209_storage, &sim_rn8209_config);
    }
    return sim_rn8209;
}

int sim_devices_init(void)
{
    if (file_store_open(&eeprom_store, g_sim.eeprom_path, 0xFFFF, 0xFF) != 0) {
        fprintf(stderr, "firmware_sim: cannot open EEPROM image %s\n",
                g_sim.eeprom_path);
        return -1;
    }
    if (file_store_open(&flash_store, g_sim.flash_path, 0x7FFFFF, 0xFF) != 0) {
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
