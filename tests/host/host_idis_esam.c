#include "tests/host/host_idis_esam.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "infra/drivers/security/esam/esam.h"
#include "targets/metering/idis_single/board/board_esam.h"

#define HOST_ESAM_BUFFER 640u
#define HOST_ESAM_AES_HEAD 36u
#define HOST_ESAM_TAG 16u
#define HOST_ESAM_STATUS_OK 0x9000u
#define HOST_ESAM_STATUS_DENIED 0x6985u
#define HOST_ESAM_STATUS_LEN 0x6700u
#define HOST_ESAM_STATUS_INS 0x6E00u

enum {
    HOST_ESAM_CMD_SHA256 = 0x32,
    HOST_ESAM_CMD_AES_GCM = 0x33,
    HOST_ESAM_CMD_RANDOM = 0x34
};

typedef struct {
    uint8_t tx[HOST_ESAM_BUFFER];
    uint16_t tx_len;
    uint8_t rx[HOST_ESAM_BUFFER];
    uint16_t rx_len;
    uint16_t rx_pos;
} host_esam_bus_t;

static host_esam_bus_t host_bus;
static nd_esam_storage_t host_esam_storage;
static nd_esam_t *host_esam_device_state;

static uint32_t host_hash(uint32_t hash, const uint8_t *data, uint16_t len)
{
    for (uint16_t i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 0x01000193u;
    }
    return hash;
}

static uint8_t host_stream(const uint8_t *key, const uint8_t *iv,
                           const uint8_t *aad, uint16_t index)
{
    uint32_t hash = host_hash(0x811C9DC5u, key, 16u);
    hash = host_hash(hash, iv, 12u);
    hash = host_hash(hash, aad, 8u);
    hash = host_hash(hash, (const uint8_t *)&index, sizeof(index));
    return (uint8_t)(hash >> 24);
}

static void host_tag(uint8_t tag[HOST_ESAM_TAG], const uint8_t *key,
                     const uint8_t *iv, const uint8_t *aad,
                     const uint8_t *cipher, uint16_t len)
{
    for (uint8_t lane = 0; lane < 4u; lane++) {
        uint32_t hash = 0x811C9DC5u ^ (uint32_t)(lane * 0x9E3779B9u);
        hash = host_hash(hash, key, 16u);
        hash = host_hash(hash, iv, 12u);
        hash = host_hash(hash, aad, 8u);
        hash = host_hash(hash, cipher, len);
        tag[lane * 4u] = (uint8_t)(hash >> 24);
        tag[lane * 4u + 1u] = (uint8_t)(hash >> 16);
        tag[lane * 4u + 2u] = (uint8_t)(hash >> 8);
        tag[lane * 4u + 3u] = (uint8_t)hash;
    }
}

static void host_reply(uint16_t status, const uint8_t *data, uint16_t len)
{
    uint8_t lrc;

    if (len > HOST_ESAM_BUFFER - 6u) {
        len = HOST_ESAM_BUFFER - 6u;
    }
    host_bus.rx[0] = 0x55u;
    host_bus.rx[1] = (uint8_t)(status >> 8);
    host_bus.rx[2] = (uint8_t)status;
    host_bus.rx[3] = (uint8_t)(len >> 8);
    host_bus.rx[4] = (uint8_t)len;
    lrc = (uint8_t)(host_bus.rx[1] ^ host_bus.rx[2] ^ host_bus.rx[3]
                    ^ host_bus.rx[4]);
    for (uint16_t i = 0; i < len; i++) {
        host_bus.rx[5 + i] = data[i];
        lrc = (uint8_t)(lrc ^ data[i]);
    }
    host_bus.rx[5 + len] = (uint8_t)~lrc;
    host_bus.rx_len = (uint16_t)(6u + len);
    host_bus.rx_pos = 0u;
}

static void host_execute(void)
{
    uint8_t output[HOST_ESAM_BUFFER];
    uint16_t out_len = 0u;
    uint16_t status = HOST_ESAM_STATUS_OK;
    const uint8_t *payload;
    uint16_t payload_len;

    if (host_bus.tx_len < 8u) {
        host_reply(HOST_ESAM_STATUS_LEN, NULL, 0u);
        return;
    }
    payload_len = (uint16_t)(((uint16_t)host_bus.tx[5] << 8)
                             | host_bus.tx[6]);
    if ((uint32_t)7u + payload_len + 1u > host_bus.tx_len) {
        host_reply(HOST_ESAM_STATUS_LEN, NULL, 0u);
        return;
    }
    payload = host_bus.tx + 7;
    if (host_bus.tx[1] != 0x80u) {
        host_reply(HOST_ESAM_STATUS_INS, NULL, 0u);
        return;
    }
    if (host_bus.tx[2] == HOST_ESAM_CMD_SHA256) {
        for (uint16_t i = 0; i < 32u; i++) {
            output[i] = (uint8_t)(host_hash(0x811C9DC5u ^ (uint32_t)i,
                                            payload, payload_len) >> 24);
        }
        out_len = 32u;
    } else if (host_bus.tx[2] == HOST_ESAM_CMD_AES_GCM) {
        uint8_t tag[HOST_ESAM_TAG];
        const uint8_t *key = payload;
        const uint8_t *iv = payload + 16;
        const uint8_t *aad = payload + 28;
        const uint8_t *data = payload + HOST_ESAM_AES_HEAD;
        if (host_bus.tx[4] == 0x01u) {
            if (payload_len < HOST_ESAM_AES_HEAD) {
                host_reply(HOST_ESAM_STATUS_LEN, NULL, 0u);
                return;
            }
            uint16_t len = (uint16_t)(payload_len - HOST_ESAM_AES_HEAD);
            if (len + HOST_ESAM_TAG > HOST_ESAM_BUFFER) {
                host_reply(HOST_ESAM_STATUS_LEN, NULL, 0u);
                return;
            }
            for (uint16_t i = 0; i < len; i++) {
                output[i] = (uint8_t)(data[i] ^ host_stream(key, iv, aad, i));
            }
            host_tag(tag, key, iv, aad, output, len);
            memcpy(output + len, tag, HOST_ESAM_TAG);
            out_len = (uint16_t)(len + HOST_ESAM_TAG);
        } else if (host_bus.tx[4] == 0x02u) {
            if (payload_len < HOST_ESAM_AES_HEAD + HOST_ESAM_TAG) {
                host_reply(HOST_ESAM_STATUS_LEN, NULL, 0u);
                return;
            }
            uint16_t len = (uint16_t)(payload_len - HOST_ESAM_AES_HEAD
                                      - HOST_ESAM_TAG);
            host_tag(tag, key, iv, aad, data, len);
            if (memcmp(tag, data + len, HOST_ESAM_TAG) != 0) {
                host_reply(HOST_ESAM_STATUS_DENIED, NULL, 0u);
                return;
            }
            for (uint16_t i = 0; i < len; i++) {
                output[i] = (uint8_t)(data[i] ^ host_stream(key, iv, aad, i));
            }
            out_len = len;
        } else {
            status = HOST_ESAM_STATUS_INS;
        }
    } else if (host_bus.tx[2] == HOST_ESAM_CMD_RANDOM) {
        if (payload_len != 2u) {
            host_reply(HOST_ESAM_STATUS_LEN, NULL, 0u);
            return;
        }
        uint16_t len = (uint16_t)(((uint16_t)payload[0] << 8) | payload[1]);
        if (len > HOST_ESAM_BUFFER) {
            host_reply(HOST_ESAM_STATUS_LEN, NULL, 0u);
            return;
        }
        for (uint16_t i = 0; i < len; i++) {
            uint16_t index = i;
            output[i] = (uint8_t)(host_hash(0x12345678u,
                                            (const uint8_t *)&index,
                                            sizeof(index)) >> 16);
        }
        out_len = len;
    } else {
        status = HOST_ESAM_STATUS_INS;
    }
    host_reply(status, output, out_len);
}

static int host_bus_transfer(void *ctx, uint8_t tx, uint8_t *rx)
{
    (void)ctx;
    if (rx == NULL) {
        if (host_bus.tx_len < HOST_ESAM_BUFFER) {
            host_bus.tx[host_bus.tx_len++] = tx;
        }
        return 0;
    }
    *rx = host_bus.rx_pos < host_bus.rx_len ? host_bus.rx[host_bus.rx_pos] : 0u;
    if (host_bus.rx_pos < host_bus.rx_len) {
        host_bus.rx_pos++;
    }
    return 0;
}

static void host_bus_cs(void *ctx, int high)
{
    (void)ctx;
    if (high) {
        if (host_bus.tx_len != 0u) {
            host_execute();
            host_bus.tx_len = 0u;
        }
        return;
    }
    host_bus.tx_len = 0u;
    host_bus.rx_pos = 0u;
}

static void host_bus_power(void *ctx, int on)
{
    (void)ctx;
    (void)on;
}

static void host_bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

static nd_esam_t *host_esam_device(void)
{
    if (host_esam_device_state == NULL) {
        static const nd_esam_config_t config = {
            .bus = {
                .ctx = NULL,
                .transfer = host_bus_transfer,
                .cs = host_bus_cs,
                .power = host_bus_power,
                .delay_us = host_bus_delay,
            },
        };
        host_esam_device_state = nd_esam_init(&host_esam_storage, &config);
    }
    return host_esam_device_state;
}

nd_esam_t *board_esam(struct nd_idis_board_state *state)
{
    (void)state;
    return host_esam_device();
}

static int host_transceive(const uint8_t head[4], uint8_t *buffer,
                           uint16_t tx_len, uint16_t *rx_len)
{
    nd_esam_t *esam = host_esam_device();
    if (esam == NULL) {
        return -1;
    }
    *rx_len = 0u;
    return nd_esam_transceive(esam, head, buffer, tx_len, buffer,
                              HOST_ESAM_BUFFER, rx_len)
                   == HOST_ESAM_STATUS_OK
               ? 0
               : -1;
}

static int host_sha256(void *ctx, const uint8_t *in, size_t len,
                       uint8_t out[32])
{
    uint8_t buffer[HOST_ESAM_BUFFER];
    const uint8_t head[4] = {0x80u, HOST_ESAM_CMD_SHA256, 0u, 1u};
    uint16_t rx_len = 0u;

    (void)ctx;
    if (in == NULL || out == NULL || len > HOST_ESAM_BUFFER) {
        return -1;
    }
    memcpy(buffer, in, len);
    if (host_transceive(head, buffer, (uint16_t)len, &rx_len) != 0
        || rx_len != 32u) {
        return -1;
    }
    memcpy(out, buffer, 32u);
    return 0;
}

static int host_aes_encrypt(void *ctx, const uint8_t key[16],
                            const uint8_t *iv, size_t iv_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t len, uint8_t *out,
                            uint8_t tag[16])
{
    uint8_t buffer[HOST_ESAM_BUFFER];
    const uint8_t head[4] = {0x80u, HOST_ESAM_CMD_AES_GCM, 0u, 1u};
    uint16_t rx_len = 0u;

    (void)ctx;
    if (key == NULL || iv == NULL || iv_len != 12u || aad == NULL
        || aad_len != 8u || in == NULL || out == NULL || tag == NULL
        || len > HOST_ESAM_BUFFER - HOST_ESAM_AES_HEAD - HOST_ESAM_TAG) {
        return -1;
    }
    memcpy(buffer, key, 16u);
    memcpy(buffer + 16, iv, 12u);
    memcpy(buffer + 28, aad, 8u);
    memcpy(buffer + HOST_ESAM_AES_HEAD, in, len);
    if (host_transceive(head, buffer,
                        (uint16_t)(HOST_ESAM_AES_HEAD + len), &rx_len) != 0
        || rx_len != len + HOST_ESAM_TAG) {
        return -1;
    }
    memcpy(out, buffer, len);
    memcpy(tag, buffer + len, HOST_ESAM_TAG);
    return 0;
}

static int host_aes_decrypt(void *ctx, const uint8_t key[16],
                            const uint8_t *iv, size_t iv_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t len, uint8_t *out,
                            const uint8_t tag[16])
{
    uint8_t buffer[HOST_ESAM_BUFFER];
    const uint8_t head[4] = {0x80u, HOST_ESAM_CMD_AES_GCM, 0u, 2u};
    uint16_t rx_len = 0u;

    (void)ctx;
    if (key == NULL || iv == NULL || iv_len != 12u || aad == NULL
        || aad_len != 8u || in == NULL || out == NULL || tag == NULL
        || len > HOST_ESAM_BUFFER - HOST_ESAM_AES_HEAD - HOST_ESAM_TAG) {
        return -1;
    }
    memcpy(buffer, key, 16u);
    memcpy(buffer + 16, iv, 12u);
    memcpy(buffer + 28, aad, 8u);
    memcpy(buffer + HOST_ESAM_AES_HEAD, in, len);
    memcpy(buffer + HOST_ESAM_AES_HEAD + len, tag, HOST_ESAM_TAG);
    if (host_transceive(head, buffer,
                        (uint16_t)(HOST_ESAM_AES_HEAD + len + HOST_ESAM_TAG),
                        &rx_len) != 0
        || rx_len != len) {
        return -1;
    }
    memcpy(out, buffer, len);
    return 0;
}

static int host_random(void *ctx, uint8_t *out, size_t len)
{
    uint8_t buffer[HOST_ESAM_BUFFER];
    const uint8_t head[4] = {0x80u, HOST_ESAM_CMD_RANDOM, 0u, 1u};
    uint16_t rx_len = 0u;

    (void)ctx;
    if (out == NULL || len == 0u || len > HOST_ESAM_BUFFER) {
        return -1;
    }
    buffer[0] = (uint8_t)(len >> 8);
    buffer[1] = (uint8_t)len;
    if (host_transceive(head, buffer, 2u, &rx_len) != 0 || rx_len != len) {
        return -1;
    }
    memcpy(out, buffer, len);
    return 0;
}

const nd_crypto_port_t *host_idis_esam_crypto(void)
{
    static const nd_crypto_port_t port = {
        .ctx = NULL,
        .aes_gcm_encrypt = host_aes_encrypt,
        .aes_gcm_decrypt = host_aes_decrypt,
        .sha256 = host_sha256,
        .random = host_random,
    };
    return &port;
}
