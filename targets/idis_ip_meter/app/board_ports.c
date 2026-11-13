#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "domain/common/store.h"
#include "infra/memory/sector_store.h"
#include "targets/idis_ip_meter/cosem/nd_measurement_port.h"
#include "infra/kernel/resource_blocks.h"
#include "nidavellir/include/kernel/device.h"
#include "infra/boards/stategrid_single_phase/ndvh_rn8209.h"
#include "infra/boards/stategrid_single_phase/relay_pins.h"
#include "infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc/lib_uart.h"
#include "cpu_surport.h"

struct instance_t;

extern const struct bus_ops_t iic_bus;
extern const struct bus_ops_t mcu_uart_bus_ops;
extern const struct bus_ops_t spi_mode3;
extern const struct driver_ops_t eeprom_driver;
extern const struct driver_ops_t rn8209_drv;
extern const struct driver_ops_t nor_flash_driver;
extern int eeprom_initialize(struct instance_t *instance,
                             const struct dev_info_t *dev);
extern int eeprom_read_chk(struct instance_t *instance,
                           const struct dev_info_t *dev, uint32_t addr,
                           uint16_t len, void *src);
extern int eeprom_write_chk(struct instance_t *instance,
                            const struct dev_info_t *dev, uint32_t addr,
                            uint16_t len, void *src);

static const struct dev_info_t eeprom_dev = {
    .dev_type = DEV_EEPROM,
    .dev_index = 1,
    .data_size = 0xFFFF,
    .dev_bus_ops = &iic_bus,
    .dev_driver_ops = &eeprom_driver,
};

static const struct dev_info_t nor_flash_dev = {
    .dev_type = DEV_FLASH,
    .dev_index = 0,
    .data_size = 0x7FFFFF,
    .dev_bus_ops = &spi_mode3,
    .dev_driver_ops = &nor_flash_driver,
};

#define BOARD_FLASH_SECTOR 4096u
static uint8_t flash_sector[BOARD_FLASH_SECTOR];

static int board_store_read(void *ctx, uint32_t offset, uint8_t *buffer,
                            size_t length)
{
    (void)ctx;
    if (length > 0xFFFFu) {
        return -1;
    }
    return eeprom_read_chk(NULL, &eeprom_dev, offset, (uint16_t)length, buffer)
               ? 0
               : -1;
}

static int board_store_write(void *ctx, uint32_t offset, const uint8_t *buffer,
                             size_t length)
{
    (void)ctx;
    if (length > 0xFFFFu) {
        return -1;
    }
    return eeprom_write_chk(NULL, &eeprom_dev, offset, (uint16_t)length,
                            (void *)buffer)
               ? 0
               : -1;
}

static int flash_read(void *ctx, uint32_t offset, uint8_t *buffer,
                      size_t length)
{
    (void)ctx;
    if (length > 0xFFFFu) {
        return -1;
    }
    return nor_flash_driver.dev_read(NULL, &nor_flash_dev, offset,
                                     (uint16_t)length, buffer)
               ? 0
               : -1;
}

static int flash_erase(void *ctx, uint32_t offset)
{
    (void)ctx;
    uint32_t address = offset;
    return nor_flash_driver.dev_control(NULL, &nor_flash_dev,
                                        CTRL_FLS_SECTOR_ERASE, &address)
               ? 0
               : -1;
}

static int flash_write(void *ctx, uint32_t offset, const uint8_t *buffer,
                       size_t length)
{
    (void)ctx;
    if (length > 0xFFFFu) {
        return -1;
    }
    return nor_flash_driver.dev_write(NULL, &nor_flash_dev, offset,
                                      (uint16_t)length, (void *)buffer)
               ? 0
               : -1;
}

static nd_sector_store_t flash_store;

static const UART_InitType rn8209_uart_config = {
    UART_MODE_Msk, UART_PARITY_EVEN_LIB, UART_WORDLEN_9B,
    UART_FIRSTBIT_LSB, 4800 * Fr_K,
};

static const struct dev_info_t rn8209_dev = {
    .dev_type = DEV_EMU,
    .dev_index = 0,
    .dev_bus_ops = &mcu_uart_bus_ops,
    .dev_driver_ops = &rn8209_drv,
    .cfg = &rn8209_uart_config,
};

static const nd_store_t board_store = {
    .ctx = NULL,
    .read = board_store_read,
    .write = board_store_write,
};

nd_store_t *board_store_port(void)
{
    return (nd_store_t *)&board_store;
}

nd_store_t *board_flash_port(void)
{
    return nd_sector_store_port(&flash_store);
}

void board_store_init(void)
{
    (void)eeprom_initialize(NULL, &eeprom_dev);
}

void board_flash_init(void)
{
    (void)nor_flash_driver.dev_initialize(NULL, &nor_flash_dev);
    nd_sector_store_init(&flash_store, NULL, flash_read, flash_erase,
                         flash_write, (uint32_t)nor_flash_dev.data_size,
                         BOARD_FLASH_SECTOR, flash_sector);
}

void board_measurement_init(void)
{
    /* Rn8209_initialize() is a no-op; the UART bus carries the config. */
    if (rn8209_dev.dev_bus_ops != NULL && rn8209_dev.dev_bus_ops->init != NULL) {
        (void)rn8209_dev.dev_bus_ops->init((size_t)rn8209_dev.cfg);
    }
    (void)rn8209_drv.dev_initialize(NULL, &rn8209_dev);
}

int board_adc_read(uint8_t channel, int32_t *value)
{
    if (value == NULL || mcu_adc_start_once(channel) == 0u) {
        return -1;
    }
    if (read_mcu_adc_measure_value(channel, value) == 0u) {
        return -1;
    }
    return 0;
}

int board_measurement_read(void *ctx, nd_measure_quantity_t quantity,
                           uint8_t phase, nd_measurement_value_t *out)
{
    (void)ctx;
    (void)phase;
    uint32_t raw = 0;
    int64_t value = 0;
    int8_t scaler = 0;
    nd_measurement_unit_t unit = ND_MEASUREMENT_UNIT_NONE;
    switch (quantity) {
    case ND_MEASURE_VOLTAGE:
        if (!rn8209_drv.dev_read(NULL, &rn8209_dev, URMS, 3, &raw)) {
            return -1;
        }
        value = (int64_t)(REAL_K_U_INIT * (float)raw) / 10;
        scaler = -1;
        unit = ND_MEASUREMENT_UNIT_VOLT;
        break;
    case ND_MEASURE_CURRENT:
    case ND_MEASURE_CURRENT_SUM:
        if (!rn8209_drv.dev_read(NULL, &rn8209_dev, IARMS, 3, &raw)) {
            return -1;
        }
        value = (int64_t)(REAL_K_I_INIT * (float)raw) / 10;
        scaler = -3;
        unit = ND_MEASUREMENT_UNIT_AMPERE;
        break;
    case ND_MEASURE_ACTIVE_POWER:
    case ND_MEASURE_TOTAL_ACTIVE_POWER:
        if (!rn8209_drv.dev_read(NULL, &rn8209_dev, POWERPA, 4, &raw)) {
            return -1;
        }
        value = (int64_t)(REAL_K_P_INIT * (float)(int32_t)raw);
        unit = ND_MEASUREMENT_UNIT_WATT;
        break;
    case ND_MEASURE_FREQUENCY:
        if (!rn8209_drv.dev_read(NULL, &rn8209_dev, UFREQ, 2, &raw)) {
            return -1;
        }
        value = raw;
        scaler = -2;
        unit = ND_MEASUREMENT_UNIT_HERTZ;
        break;
    default:
        return -1;
    }
    *out = (nd_measurement_value_t){
        .value = value,
        .scaler = scaler,
        .unit = unit,
        .phase = phase,
    };
    return 0;
}

void board_relay_apply(int connected)
{
    if (connected) {
        nd_relay_on_pulse(1);
    } else {
        nd_relay_off_pulse(1);
    }
    mcu_delay_us(8000);
    nd_relay_on_pulse(0);
    nd_relay_off_pulse(0);
}
