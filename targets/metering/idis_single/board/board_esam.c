#include "targets/metering/idis_single/board/board_esam.h"

#include <stddef.h>
#include <string.h>

#include "cpu_surport.h"
#include "domains/common/secure_wipe.h"
#include "targets/metering/idis_single/board/board_state.h"
#include "targets/metering/idis_single/board/esam_pins.h"
#include "targets/metering/idis_single/board/spi_driver.h"
#include "lib_ana.h"

#define ND_ESAM_CRYPTO_AES_HEAD 36u
#define ND_ESAM_CRYPTO_TAG 16u
#define ND_ESAM_CRYPTO_AAD_BYTES 8u
#define ND_ESAM_STATUS_OK 0x9000u
enum {
    ND_ESAM_CMD_SHA256 = 0x32,
    ND_ESAM_CMD_AES_GCM = 0x33,
    ND_ESAM_CMD_RANDOM = 0x34
};

static int bus_transfer(void *ctx, uint8_t tx, uint8_t *rx)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;

    if (state == NULL) {
        return -1;
    }
    if (rx == NULL) {
        return nd_board_spi_transfer(state, ND_BOARD_SPI_ESAM, &tx, NULL, 1) == 0
                   ? 0
                   : -1;
    }
    if (ANA_GetStatus(ANA_STATUS_VDCINDROP)) {
        return ND_ESAM_BUS_POWER_DOWN;
    }
    mcu_clear_watchdog();
    return nd_board_spi_transfer(state, ND_BOARD_SPI_ESAM, NULL, rx, 1) == 0
               ? 0
               : -1;
}

static void bus_cs(void *ctx, int high)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;

    if (high) {
        nd_board_spi_flush(state, ND_BOARD_SPI_ESAM);
    }
    nd_esam_cs_set(high);
}

static void bus_power(void *ctx, int on)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;

    if (on) {
        nd_esam_power_set(1);
        nd_board_spi_select(state, ND_BOARD_SPI_ESAM, 1);
        (void)mcu_delay_ms_power_down_quit(100);
        return;
    }
    nd_esam_power_set(0);
    nd_board_spi_select(state, ND_BOARD_SPI_ESAM, 0);
}

static void bus_delay(void *ctx, uint32_t us)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;

    /* The driver holds CS after the last request byte; clock staged DMA
       before that hold so the chip sees the same transfer-then-hold order. */
    nd_board_spi_flush(state, ND_BOARD_SPI_ESAM);
    mcu_clear_watchdog();
    mcu_delay_us((uint16_t)us);
}

nd_esam_t *board_esam(struct nd_idis_board_state *state)
{
    if (state == NULL) {
        return NULL;
    }
    if (state->esam == NULL) {
        nd_esam_config_t config = {
            .bus = {
                .ctx = state,
                .transfer = bus_transfer,
                .cs = bus_cs,
                .power = bus_power,
                .delay_us = bus_delay,
            },
        };
        state->esam = nd_esam_init(&state->esam_storage, &config);
    }
    return state->esam;
}

static int esam_crypto_transceive(nd_idis_board_state_t *state,
                                  const uint8_t head[4], uint8_t *buffer,
                                  uint16_t tx_len, uint16_t *rx_len)
{
    nd_esam_t *esam = board_esam(state);

    if (esam == NULL) {
        return -1;
    }
    *rx_len = 0u;
    return nd_esam_transceive(esam, head, buffer, tx_len, buffer,
                              ND_ESAM_CRYPTO_BUFFER, rx_len)
                   == ND_ESAM_STATUS_OK
               ? 0
               : -1;
}

static int esam_crypto_sha256(void *ctx, const uint8_t *in, size_t len,
                              uint8_t out[32])
{
    nd_idis_board_state_t *state = ctx;
    uint8_t *buffer;
    const uint8_t head[4] = {0x80u, ND_ESAM_CMD_SHA256, 0x00u, 0x01u};
    uint16_t rx_len = 0u;
    int result = -1;

    if (state == NULL || in == NULL || out == NULL
        || len > ND_ESAM_CRYPTO_BUFFER) {
        return -1;
    }
    buffer = state->esam_crypto_buf;
    memcpy(buffer, in, len);
    if (esam_crypto_transceive(state, head, buffer, (uint16_t)len, &rx_len)
            == 0
        && rx_len == 32u) {
        memcpy(out, buffer, 32u);
        result = 0;
    }
    nd_secure_wipe(buffer, ND_ESAM_CRYPTO_BUFFER);
    return result;
}

static int esam_crypto_aes(void *ctx, int decrypt, const uint8_t key[16],
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *aad, size_t aad_len,
                           const uint8_t *in, size_t len, uint8_t *out,
                           const uint8_t *tag_in, uint8_t *tag_out)
{
    nd_idis_board_state_t *state = ctx;
    uint8_t *buffer;
    uint8_t head[4] = {0x80u, ND_ESAM_CMD_AES_GCM, 0x00u,
                       (uint8_t)(decrypt ? 0x02u : 0x01u)};
    uint16_t rx_len = 0u;
    size_t tail = decrypt ? ND_ESAM_CRYPTO_TAG : 0u;
    int result = -1;

    if (state == NULL || key == NULL || iv == NULL || iv_len != 12u
        || aad == NULL || aad_len != ND_ESAM_CRYPTO_AAD_BYTES || in == NULL
        || out == NULL || (decrypt ? tag_in == NULL : tag_out == NULL)
        || len > ND_ESAM_CRYPTO_BUFFER - ND_ESAM_CRYPTO_AES_HEAD
                       - ND_ESAM_CRYPTO_TAG) {
        return -1;
    }
    buffer = state->esam_crypto_buf;
    memcpy(buffer, key, 16u);
    memcpy(buffer + 16, iv, 12u);
    memcpy(buffer + 28, aad, ND_ESAM_CRYPTO_AAD_BYTES);
    memcpy(buffer + ND_ESAM_CRYPTO_AES_HEAD, in, len);
    if (decrypt) {
        memcpy(buffer + ND_ESAM_CRYPTO_AES_HEAD + len, tag_in,
               ND_ESAM_CRYPTO_TAG);
    }
    if (esam_crypto_transceive(
            state, head, buffer,
            (uint16_t)(ND_ESAM_CRYPTO_AES_HEAD + len + tail),
            &rx_len) == 0
        && rx_len == len + (decrypt ? 0u : ND_ESAM_CRYPTO_TAG)) {
        memcpy(out, buffer, len);
        if (!decrypt) {
            memcpy(tag_out, buffer + len, ND_ESAM_CRYPTO_TAG);
        }
        result = 0;
    }
    nd_secure_wipe(buffer, ND_ESAM_CRYPTO_BUFFER);
    return result;
}

static int esam_crypto_aes_encrypt(void *ctx, const uint8_t key[16],
                                   const uint8_t *iv, size_t iv_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t len,
                                   uint8_t *out, uint8_t tag[16])
{
    return esam_crypto_aes(ctx, 0, key, iv, iv_len, aad, aad_len, in, len,
                           out, NULL, tag);
}

static int esam_crypto_aes_decrypt(void *ctx, const uint8_t key[16],
                                   const uint8_t *iv, size_t iv_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t len,
                                   uint8_t *out, const uint8_t tag[16])
{
    return esam_crypto_aes(ctx, 1, key, iv, iv_len, aad, aad_len, in, len,
                           out, tag, NULL);
}

static int esam_crypto_random(void *ctx, uint8_t *out, size_t len)
{
    nd_idis_board_state_t *state = ctx;
    uint8_t *buffer;
    const uint8_t head[4] = {0x80u, ND_ESAM_CMD_RANDOM, 0x00u, 0x01u};
    uint16_t rx_len = 0u;
    int result = -1;

    if (state == NULL || out == NULL || len == 0u
        || len > ND_ESAM_CRYPTO_BUFFER) {
        return -1;
    }
    buffer = state->esam_crypto_buf;
    buffer[0] = (uint8_t)(len >> 8);
    buffer[1] = (uint8_t)len;
    if (esam_crypto_transceive(state, head, buffer, 2u, &rx_len) == 0
        && rx_len == len) {
        memcpy(out, buffer, len);
        result = 0;
    }
    nd_secure_wipe(buffer, ND_ESAM_CRYPTO_BUFFER);
    return result;
}

nd_crypto_port_t *board_esam_crypto(nd_idis_board_state_t *state,
                                    nd_crypto_port_t *port)
{
    if (state == NULL || port == NULL || board_esam(state) == NULL) {
        return NULL;
    }
    *port = (nd_crypto_port_t){
        .ctx = state,
        .aes_gcm_encrypt = esam_crypto_aes_encrypt,
        .aes_gcm_decrypt = esam_crypto_aes_decrypt,
        .sha256 = esam_crypto_sha256,
        .random = esam_crypto_random,
    };
    return port;
}
