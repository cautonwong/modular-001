#ifndef ND_V8500_SPI_H
#define ND_V8500_SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "target.h"
#include "core_cm0.h"

/* Target pin binding supplied by the board's gpio file. */
void nd_spi_flash_power_set(int on);
void nd_spi_cs_attention(void);
void nd_spi_clk_attention(void);
void nd_spi_mosi_attention(void);
void nd_spi_miso_input(void);
void nd_spi_mosi_output(void);
void nd_spi_sck_output(void);
void nd_spi_cs_set(int high);
void nd_spi_sck_set(int high);
void nd_spi_mosi_set(int high);
int nd_spi_miso_read(void);

static inline int nd_v8500_spi_bus_init(void)
{
    nd_spi_cs_attention();
    nd_spi_clk_attention();
    nd_spi_mosi_attention();
    nd_spi_miso_input();
    nd_spi_mosi_output();
    nd_spi_mosi_set(1);
    nd_spi_sck_output();
    nd_spi_sck_set(0);
    return nd_spi_miso_read() != 0;
}

static inline void nd_v8500_spi_send_byte_mode3(uint8_t byte)
{
    uint32_t send_byte = byte;

    nd_spi_sck_set(0);
    for (uint8_t bit = 0; bit < 8; bit++) {
        nd_spi_mosi_set((send_byte & 0x80u) != 0u);
        nd_spi_sck_set(1);
        nd_spi_sck_set(0);
        send_byte <<= 1;
    }
}

static inline void nd_v8500_spi_recive_byte_mode3(uint8_t *byte)
{
    uint32_t rcv_byte = 0;

    for (uint8_t bit = 0; bit < 8; bit++) {
        nd_spi_sck_set(1);
        rcv_byte = (rcv_byte << 1) + (uint32_t)(nd_spi_miso_read() != 0);
        nd_spi_sck_set(0);
    }
    *byte = (uint8_t)(rcv_byte & 0x000000ffu);
}

static inline void nd_v8500_spi_select(int active)
{
    if (active) {
        nd_spi_sck_set(0);
        nd_spi_cs_set(0);
    } else {
        nd_spi_cs_set(1);
        nd_spi_sck_set(0);
    }
}

#if defined(__GNUC__)
__attribute__((always_inline))
#endif
static inline int nd_v8500_spi_transfer_flash(const uint8_t *tx,
                                              uint8_t *rx, uint16_t len)
{
    if (tx != NULL && rx != NULL) {
        return -1;
    }
    if (tx != NULL) {
        while (len > 0) {
            nd_v8500_spi_send_byte_mode3(*tx);
            tx++;
            len--;
        }
        return 0;
    }
    while (rx != NULL && len > 0) {
        nd_v8500_spi_recive_byte_mode3(rx);
        rx++;
        len--;
    }
    return rx != NULL ? 0 : -1;
}

#endif
