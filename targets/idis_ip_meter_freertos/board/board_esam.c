#include "targets/idis_ip_meter_freertos/board/board_esam.h"

#include <stddef.h>

#include "cpu_surport.h"
#include "targets/idis_ip_meter_freertos/board/board_ops.h"
#include "targets/idis_ip_meter_freertos/board/esam_pins.h"
#include "lib_ana.h"
#include "nidavellir.h"

static int bus_transfer(void *ctx, uint8_t tx, uint8_t *rx)
{
    (void)ctx;
    if (rx == NULL) {
        (void)mcu_spi_ops.tx(tx, 0);
        return 0;
    }
    if (ANA_GetStatus(ANA_STATUS_VDCINDROP)) {
        return ND_ESAM_BUS_POWER_DOWN;
    }
    mcu_clear_watchdog();
    (void)mcu_spi_ops.rx(rx, 0);
    return 0;
}

static void bus_cs(void *ctx, int high)
{
    (void)ctx;
    nd_esam_cs_set(high);
}

static void bus_power(void *ctx, int on)
{
    (void)ctx;
    if (on) {
        nd_esam_power_set(1);
        mcu_spi_ops.ctrl(START, 0);
        (void)mcu_spi_ops.init(0);
        (void)mcu_delay_ms_power_down_quit(100);
        return;
    }
    nd_esam_power_set(0);
    mcu_spi_ops.ctrl(STOP, 0);
}

static void bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    mcu_clear_watchdog();
    mcu_delay_us((uint16_t)us);
}

static nd_esam_storage_t esam_storage;
static nd_esam_t *esam;

static const nd_esam_config_t esam_config = {
    .bus = {
        .ctx = NULL,
        .transfer = bus_transfer,
        .cs = bus_cs,
        .power = bus_power,
        .delay_us = bus_delay,
    },
};

nd_esam_t *board_esam(void)
{
    if (esam == NULL) {
        esam = nd_esam_init(&esam_storage, &esam_config);
    }
    return esam;
}
