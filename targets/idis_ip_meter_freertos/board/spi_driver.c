/**
 * @ingroup    drivers_spi_bus
 * @brief      spi 总线驱动
 *
 * @{
 * @file
 *
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "target.h"
#include "core_cm0.h"
#include "cpu_surport.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "targets/idis_ip_meter_freertos/board/spi_driver.h"
#include "targets/idis_ip_meter_freertos/board/spi_pins.h"




#define SPI_DELAY()        {__NOP(); __NOP(); __NOP();__NOP();__NOP();__NOP();__NOP();__NOP();__NOP();__NOP();}




static int spi_bus_init(void)
{
    //开漏
    nd_spi_cs_attention();

    nd_spi_clk_attention();

    nd_spi_mosi_attention();

    nd_spi_miso_input();

    nd_spi_mosi_output();

    nd_spi_mosi_set(1);

    nd_spi_sck_output();

    nd_spi_sck_set(0);



    if (nd_spi_miso_read())
    {
        return true;
    }

    return false;
}


static int spi_send_byte_mode3(uint8_t byte)
{
    register uint32_t send_byte = byte;
    nd_spi_sck_set(0);
    if (send_byte & 0x80)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);
    if (send_byte & 0x40)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);
    if (send_byte & 0x20)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);
    if (send_byte & 0x10)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);
    if (send_byte & 0x08)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);
    if (send_byte & 0x04)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);
    if (send_byte & 0x02)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);
    if (send_byte & 0x01)
    {
        nd_spi_mosi_set(1);
    }
    else
    {
        nd_spi_mosi_set(0);
    }
    nd_spi_sck_set(1);
    nd_spi_sck_set(0);

    return true;
}


static int spi_recive_byte_mode3(uint8_t *byte)
{
    register uint32_t rcv_byte = 0;

    nd_spi_sck_set(1);
    rcv_byte += (nd_spi_miso_read() << 7);
    nd_spi_sck_set(0);

    nd_spi_sck_set(1);
    rcv_byte += (nd_spi_miso_read() << 6);
    nd_spi_sck_set(0);

    nd_spi_sck_set(1);
    rcv_byte += (nd_spi_miso_read() << 5);
    nd_spi_sck_set(0);

    nd_spi_sck_set(1);
    rcv_byte += (nd_spi_miso_read() << 4);
    nd_spi_sck_set(0);

    nd_spi_sck_set(1);
    rcv_byte += (nd_spi_miso_read() << 3);
    nd_spi_sck_set(0);

    nd_spi_sck_set(1);
    rcv_byte += (nd_spi_miso_read() << 2);
    nd_spi_sck_set(0);

    nd_spi_sck_set(1);
    rcv_byte += (nd_spi_miso_read() << 1);
    nd_spi_sck_set(0);

    nd_spi_sck_set(1);
    rcv_byte += nd_spi_miso_read();
    nd_spi_sck_set(0);

    *byte = rcv_byte & 0x000000ff;

    return true;
}




static void spi_ctrl(uint8_t ctrl)
{
    switch(ctrl)
    {
        case START:
              nd_spi_sck_set(0);
              nd_spi_cs_set(0);
              break;
        case STOP:
              nd_spi_cs_set(1);
              nd_spi_sck_set(0);
              break;
        default:
          break;
    }
}


void nd_board_spi_init(nd_board_spi_t bus)
{
    if (bus == ND_BOARD_SPI_FLASH) {
        (void)spi_bus_init();
    }
}


void nd_board_spi_select(nd_board_spi_t bus, int active)
{
    if (bus == ND_BOARD_SPI_FLASH) {
        spi_ctrl(active ? START : STOP);
        return;
    }
    if (active) {
        v85xxp_spi_ctrl(START, 0);
        (void)mcu_spi_bus_init(0, 0);
    } else {
        v85xxp_spi_ctrl(STOP, 0);
    }
}


int nd_board_spi_transfer(nd_board_spi_t bus, const uint8_t *tx, uint8_t *rx,
                          uint16_t len)
{
    if (bus == ND_BOARD_SPI_FLASH) {
        if (tx != NULL) {
            while (len > 0) {
                if (!spi_send_byte_mode3(*tx)) {
                    return -1;
                }
                tx++;
                len--;
            }
            return 0;
        }
        while (rx != NULL && len > 0) {
            if (!spi_recive_byte_mode3(rx)) {
                return -1;
            }
            rx++;
            len--;
        }
        return rx != NULL ? 0 : -1;
    }
    if (tx == NULL && rx == NULL) {
        return -1;
    }
    while (len > 0) {
        if (tx != NULL) {
            if (!mcu_spi_send_byte(*tx, 0)) {
                return -1;
            }
            tx++;
        } else {
            if (!mcu_spi_recive_byte(rx, 0)) {
                return -1;
            }
            rx++;
        }
        len--;
    }
    return 0;
}

/** @} */
