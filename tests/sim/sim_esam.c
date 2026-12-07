#include "sim.h"

#include <string.h>

#include "targets/metering/stategrid_single/board/board_esam.h"

/*
 * Scriptable ESAM chip model.
 *
 * The real driver clocks a framed command over SPI: 0x55, the four-byte
 * command head, a two-byte payload length, the payload and an inverted
 * checksum. The model executes the command when the chip select is raised
 * after a write burst and replays the framed answer on the following read
 * burst. `esam ok|deny|fault` in the scenario selects the outcome: allow,
 * reject every verification with 0x6985, or drop the bus for a chip fault.
 *
 * MAC convention (mirrored by the acceptance helpers): four bytes of FNV-1a
 * over the command head followed by the plaintext bytes. The SID verification
 * uses the low byte of the wire SID as the model mode: bit0 = ciphertext,
 * bit1 = SID without a MAC. Ciphertext bytes go through a reversible XOR
 * transform so the twin actually exercises encryption/decryption; the RN
 * commands are modelled for plaintext only.
 */

enum {
    SIM_ESAM_TX_MAX = 2048,
    SIM_ESAM_RX_MAX = 2048,
    SIM_ESAM_RN_LEN = 16,
    SIM_ESAM_MAC_LEN = 4,
    SIM_ESAM_CIPHER_XOR = 0x5A,
    SIM_ESAM_STATUS_OK = 0x9000,
    SIM_ESAM_STATUS_LEN = 0x6700,
    SIM_ESAM_STATUS_DENIED = 0x6985,
    SIM_ESAM_STATUS_INS = 0x6E00
};

static uint8_t sim_esam_mode = SIM_ESAM_OK;

typedef struct {
    uint8_t tx[SIM_ESAM_TX_MAX];
    uint16_t tx_len;
    uint8_t rx[SIM_ESAM_RX_MAX];
    uint16_t rx_len;
    uint16_t rx_pos;
} sim_esam_bus_t;

static sim_esam_bus_t bus;
static nd_esam_storage_t esam_storage;
static nd_esam_t *esam_device;

void sim_esam_set_mode(uint8_t mode)
{
    sim_esam_mode = mode;
}

static uint32_t esam_hash(uint32_t hash, const uint8_t *data, uint16_t len)
{
    uint16_t i;

    for (i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 0x01000193u;
    }
    return hash;
}

static void esam_mac(uint8_t mac[4], const uint8_t head[4],
                     const uint8_t *data, uint16_t len)
{
    uint32_t hash = esam_hash(0x811C9DC5u, head, 4);

    hash = esam_hash(hash, data, len);
    mac[0] = (uint8_t)(hash >> 24);
    mac[1] = (uint8_t)(hash >> 16);
    mac[2] = (uint8_t)(hash >> 8);
    mac[3] = (uint8_t)hash;
}

static void esam_reply(uint16_t status, const uint8_t *data, uint16_t len)
{
    uint8_t lrc;
    uint16_t i;

    if (len > (SIM_ESAM_RX_MAX - 6u)) {
        len = SIM_ESAM_RX_MAX - 6u;
    }
    bus.rx[0] = 0x55;
    bus.rx[1] = (uint8_t)(status >> 8);
    bus.rx[2] = (uint8_t)status;
    bus.rx[3] = (uint8_t)(len >> 8);
    bus.rx[4] = (uint8_t)len;
    lrc = (uint8_t)(bus.rx[1] ^ bus.rx[2] ^ bus.rx[3] ^ bus.rx[4]);
    for (i = 0; i < len; i++) {
        bus.rx[5 + i] = data[i];
        lrc = (uint8_t)(lrc ^ data[i]);
    }
    bus.rx[5 + len] = (uint8_t)~lrc;
    bus.rx_len = (uint16_t)(6 + len);
    bus.rx_pos = 0;
}

static void esam_crypt(uint8_t *data, uint16_t len)
{
    uint16_t i;

    for (i = 0; i < len; i++) {
        data[i] ^= SIM_ESAM_CIPHER_XOR;
    }
}

static uint16_t esam_sid_verify(const uint8_t head[4], const uint8_t *payload,
                                uint16_t len, uint8_t *out, uint16_t *out_len)
{
    uint8_t mode = (uint8_t)(head[3] & 0x03u);
    int sid_only = (mode & 0x02u) != 0;
    int cipher = (mode & 0x01u) != 0;
    uint16_t data_len = len;
    uint8_t mac[4];

    if (!sid_only) {
        if (len < SIM_ESAM_MAC_LEN) {
            return SIM_ESAM_STATUS_LEN;
        }
        data_len = (uint16_t)(len - SIM_ESAM_MAC_LEN);
    }
    if (data_len != 0u) {
        memcpy(out, payload, data_len);
        if (cipher) {
            esam_crypt(out, data_len);
        }
    }
    if (sim_esam_mode == SIM_ESAM_DENY) {
        return SIM_ESAM_STATUS_DENIED;
    }
    if (!sid_only) {
        /* The wire MAC covers the plaintext data unit. */
        esam_mac(mac, head, out, data_len);
        if (memcmp(mac, payload + data_len, SIM_ESAM_MAC_LEN) != 0) {
            return SIM_ESAM_STATUS_DENIED;
        }
    }
    *out_len = data_len;
    return SIM_ESAM_STATUS_OK;
}

static void esam_execute(void)
{
    const uint8_t *head;
    const uint8_t *payload;
    uint16_t payload_len;
    uint8_t data[SIM_ESAM_RX_MAX];
    uint8_t mac[4];
    uint16_t len = 0;
    uint16_t status = SIM_ESAM_STATUS_OK;
    uint16_t i;

    if (sim_esam_mode == SIM_ESAM_FAULT) {
        bus.rx_len = 0; /* no answer; the driver times out and flags the chip */
        bus.rx_pos = 0;
        return;
    }
    if (bus.tx_len < 8u) {
        esam_reply(SIM_ESAM_STATUS_LEN, NULL, 0);
        return;
    }
    head = bus.tx + 1;
    payload_len = (uint16_t)(((uint16_t)bus.tx[5] << 8) | bus.tx[6]);
    if (((uint32_t)7u + payload_len + 1u) > bus.tx_len) {
        esam_reply(SIM_ESAM_STATUS_LEN, NULL, 0);
        return;
    }
    payload = bus.tx + 7;

    if (head[0] == 0x80u) {
        switch (head[1]) {
        case 0x36u: /* ESAM information reads */
            if (head[3] == 0x08u) {
                data[0] = 0;
                len = 1;
            } else if ((head[3] == 0x05u) || (head[3] == 0x14u)) {
                data[0] = 0;
                data[1] = 0;
                data[2] = 0;
                data[3] = 1; /* one minute ESAM session */
                len = 4;
            } else {
                memset(data, 0, 5);
                len = 5;
            }
            break;
        case 0x2Cu: /* meter number read: keep the meter-base record */
            status = SIM_ESAM_STATUS_DENIED;
            break;
        case 0x0Eu: /* RN plaintext: MAC only, or the report ack check */
            if (head[3] == 0x81u) {
                if (payload_len < SIM_ESAM_MAC_LEN) {
                    status = SIM_ESAM_STATUS_LEN;
                    break;
                }
                esam_mac(mac, head, payload,
                         (uint16_t)(payload_len - SIM_ESAM_MAC_LEN));
                if ((sim_esam_mode == SIM_ESAM_DENY)
                    || (memcmp(mac, payload + payload_len - SIM_ESAM_MAC_LEN,
                               SIM_ESAM_MAC_LEN) != 0)) {
                    status = SIM_ESAM_STATUS_DENIED;
                }
                break;
            }
            esam_mac(mac, head, payload, payload_len);
            memcpy(data, mac, SIM_ESAM_MAC_LEN);
            len = SIM_ESAM_MAC_LEN;
            break;
        case 0x0Au: /* RN ciphertext: return the decrypted data */
            if (sim_esam_mode == SIM_ESAM_DENY) {
                status = SIM_ESAM_STATUS_DENIED;
                break;
            }
            if (payload_len < SIM_ESAM_RN_LEN) {
                status = SIM_ESAM_STATUS_LEN;
                break;
            }
            memcpy(data, payload + SIM_ESAM_RN_LEN,
                   (size_t)(payload_len - SIM_ESAM_RN_LEN));
            len = (uint16_t)(payload_len - SIM_ESAM_RN_LEN);
            break;
        case 0x10u: /* RN ciphertext plus MAC */
            if (sim_esam_mode == SIM_ESAM_DENY) {
                status = SIM_ESAM_STATUS_DENIED;
                break;
            }
            if (payload_len < SIM_ESAM_RN_LEN) {
                status = SIM_ESAM_STATUS_LEN;
                break;
            }
            memcpy(data, payload + SIM_ESAM_RN_LEN,
                   (size_t)(payload_len - SIM_ESAM_RN_LEN));
            esam_mac(mac, head, payload, payload_len);
            memcpy(data + payload_len - SIM_ESAM_RN_LEN, mac,
                   SIM_ESAM_MAC_LEN);
            len = (uint16_t)(payload_len - SIM_ESAM_RN_LEN + SIM_ESAM_MAC_LEN);
            break;
        case 0x14u: /* report signature */
            esam_mac(mac, head, payload, payload_len);
            for (i = 0; i < 16u; i++) {
                data[i] = mac[i % SIM_ESAM_MAC_LEN];
            }
            len = 16;
            break;
        default:
            status = SIM_ESAM_STATUS_INS;
            break;
        }
    } else if ((head[0] == 0x81u) || (head[0] == 0x82u)) {
        if (head[1] == 0x02u) { /* CONNECT key consult */
            uint16_t want = (head[0] == 0x82u) ? 64u : 48u;

            memset(data, 0, want);
            memcpy(data, payload,
                   (payload_len < want) ? payload_len : want);
            esam_mac(mac, head, payload, payload_len);
            memcpy(data + want, mac, SIM_ESAM_MAC_LEN);
            len = (uint16_t)(want + SIM_ESAM_MAC_LEN);
        } else if ((head[1] == 0x1Cu) || (head[1] == 0x24u)) {
            int cipher = (head[3] == 0x12u) || (head[3] == 0xA6u)
                         || (head[3] == 0xA7u);
            int with_mac = (head[3] != 0x12u) && (head[3] != 0xA6u);

            memcpy(data, payload, payload_len);
            if (cipher) {
                esam_crypt(data, payload_len);
            }
            len = payload_len;
            if (with_mac) {
                esam_mac(mac, head, payload, payload_len);
                memcpy(data + payload_len, mac, SIM_ESAM_MAC_LEN);
                len = (uint16_t)(payload_len + SIM_ESAM_MAC_LEN);
            }
        } else {
            status = SIM_ESAM_STATUS_INS;
        }
    } else {
        uint16_t sid_len = 0;

        status = esam_sid_verify(head, payload, payload_len, data, &sid_len);
        len = (status == SIM_ESAM_STATUS_OK) ? sid_len : 0u;
    }
    esam_reply(status, data, len);
}

static int esam_bus_transfer(void *ctx, uint8_t tx, uint8_t *rx)
{
    (void)ctx;
    if (rx == NULL) {
        if (bus.tx_len < SIM_ESAM_TX_MAX) {
            bus.tx[bus.tx_len++] = tx;
        }
        return 0;
    }
    *rx = (bus.rx_pos < bus.rx_len) ? bus.rx[bus.rx_pos] : 0x00u;
    if (bus.rx_pos < bus.rx_len) {
        bus.rx_pos++;
    }
    return 0;
}

static void esam_bus_cs(void *ctx, int high)
{
    (void)ctx;
    if (high) {
        if (bus.tx_len != 0u) {
            esam_execute();
            bus.tx_len = 0;
        }
        return;
    }
    bus.tx_len = 0;
    bus.rx_pos = 0;
}

static void esam_bus_power(void *ctx, int on)
{
    (void)ctx;
    (void)on;
}

static void esam_bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    (void)us;
}

nd_esam_t *board_esam(stategrid_board_state_t *state)
{
    static const nd_esam_config_t config = {
        .bus = {
            .ctx = NULL,
            .transfer = esam_bus_transfer,
            .cs = esam_bus_cs,
            .power = esam_bus_power,
            .delay_us = esam_bus_delay,
        },
    };

    (void)state;
    if (esam_device == NULL) {
        esam_device = nd_esam_init(&esam_storage, &config);
    }
    return esam_device;
}
