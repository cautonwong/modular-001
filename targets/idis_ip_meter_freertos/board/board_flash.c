#include "targets/idis_ip_meter_freertos/board/board_flash.h"

#include "targets/idis_ip_meter_freertos/board/board_ops.h"
#include "targets/idis_ip_meter_freertos/board/spi_pins.h"
#include "cpu_surport.h"
#include "nidavellir.h"

static int bus_select(void *ctx, int active)
{
    const struct bus_ops_t *ops = &spi_mode3;

    (void)ctx;
    ops->ctrl(active ? START : STOP, ops->bus_index);
    return 0;
}

static int bus_transfer(void *ctx, const uint8_t *tx, uint16_t tx_len,
                        uint8_t *rx, uint16_t rx_len)
{
    const struct bus_ops_t *ops = &spi_mode3;
    size_t index = ops->bus_index;
    int ok = 1;

    (void)ctx;
    while (ok && tx_len > 0) {
        ok = ops->tx(*tx, index);
        tx++;
        tx_len--;
    }
    while (ok && rx_len > 0) {
        ok = ops->rx(rx, index);
        rx++;
        rx_len--;
    }
    return ok ? 0 : -1;
}

static void bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    mcu_delay_us((uint16_t)us);
}

static nd_mx25l3206e_storage_t flash_storage;
static nd_mx25l3206e_t *flash;

static const nd_mx25l3206e_config_t flash_config = {
    .bus = {
        .ctx = NULL,
        .select = bus_select,
        .transfer = bus_transfer,
        .delay_us = bus_delay,
    },
    .size = BOARD_FLASH_SIZE,
};

nd_mx25l3206e_t *board_flash(void)
{
    if (flash == NULL) {
        nd_spi_flash_power_set(1);
        if (spi_mode3.init != NULL) {
            (void)spi_mode3.init(spi_mode3.bus_index);
        }
        flash = nd_mx25l3206e_init(&flash_storage, &flash_config);
    }
    return flash;
}
