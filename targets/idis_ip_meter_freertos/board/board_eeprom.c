#include "targets/idis_ip_meter_freertos/board/board_eeprom.h"

#include "targets/idis_ip_meter_freertos/board/board_ops.h"
#include "cpu_surport.h"
#include "nidavellir.h"

#define ND_EEPROM_ERROR_JUDGE 5u

uint8_t DEVICE_ERR = 0;
static uint8_t error_streak;

static void note_result(int ok)
{
    if (ok) {
        error_streak = 0;
        DEVICE_ERR &= (uint8_t)~(1u << 1);
        return;
    }
    if (error_streak < ND_EEPROM_ERROR_JUDGE) {
        error_streak++;
    }
    if (error_streak >= ND_EEPROM_ERROR_JUDGE) {
        DEVICE_ERR |= (uint8_t)(1u << 1);
    }
}

static int bus_write(void *ctx, uint8_t device, uint16_t addr,
                     const uint8_t *buf, uint16_t len)
{
    const struct bus_ops_t *ops = &iic_bus;
    size_t index = ops->bus_index;
    int ok = 1;

    (void)ctx;
    ops->ctrl(START, index);
    ok = ops->tx(device, index)
         && ops->tx((uint8_t)(addr >> 8), index)
         && ops->tx((uint8_t)addr, index);
    while (ok && len > 0) {
        ok = ops->tx(*buf, index);
        buf++;
        len--;
    }
    ops->ctrl(STOP, index);
    note_result(ok);
    return ok ? 0 : -1;
}

static int bus_read(void *ctx, uint8_t device, uint16_t addr, uint8_t *buf,
                    uint16_t len)
{
    const struct bus_ops_t *ops = &iic_bus;
    size_t index = ops->bus_index;
    int ok = 1;

    (void)ctx;
    ops->ctrl(START, index);
    ok = ops->tx(device, index)
         && ops->tx((uint8_t)(addr >> 8), index)
         && ops->tx((uint8_t)addr, index);
    ops->ctrl(START, index);
    ok = ok && ops->tx((uint8_t)(device | 0x01u), index);
    while (ok && len > 0) {
        uint8_t byte;
        ops->rx(&byte, index);
        ops->ctrl(len > 1 ? ACK_1 : ACK_0, index);
        *buf = byte;
        buf++;
        len--;
    }
    ops->ctrl(STOP, index);
    note_result(ok);
    return ok ? 0 : -1;
}

static void bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    mcu_clear_watchdog();
    mcu_delay_us((uint16_t)us);
}

static nd_eeprom_storage_t eeprom_storage;
static nd_eeprom_t *eeprom;

static const nd_eeprom_config_t eeprom_config = {
    .bus = {
        .ctx = NULL,
        .write = bus_write,
        .read = bus_read,
        .delay_us = bus_delay,
    },
    .device_address = 0xA0,
    .page_size = 0x80,
    .size = 0xFFFF,
};

nd_eeprom_t *board_eeprom(void)
{
    if (eeprom == NULL) {
        if (iic_bus.init != NULL) {
            (void)iic_bus.init(iic_bus.bus_index);
        }
        eeprom = nd_eeprom_init(&eeprom_storage, &eeprom_config);
    }
    return eeprom;
}
