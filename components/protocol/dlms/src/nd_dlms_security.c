#include "components/protocol/dlms/include/nd_dlms_security.h"

#include <string.h>

#include "domains/common/secure_wipe.h"

#define ND_DLMS_SECURE_MAGIC 0xD1u
#define ND_DLMS_SECURE_VERSION 0x01u

static void secure_header(uint8_t header[ND_DLMS_SECURE_HEADER_BYTES],
                          uint32_t frame_counter, size_t plain_len)
{
    header[0] = ND_DLMS_SECURE_MAGIC;
    header[1] = ND_DLMS_SECURE_VERSION;
    header[2] = (uint8_t)(frame_counter >> 24);
    header[3] = (uint8_t)(frame_counter >> 16);
    header[4] = (uint8_t)(frame_counter >> 8);
    header[5] = (uint8_t)frame_counter;
    header[6] = (uint8_t)(plain_len >> 8);
    header[7] = (uint8_t)plain_len;
}

static void secure_iv(uint8_t iv[12], const uint8_t system_title[8],
                      const uint8_t header[ND_DLMS_SECURE_HEADER_BYTES])
{
    memcpy(iv, system_title, 8u);
    memcpy(iv + 8, header + 2, 4u);
}

int nd_dlms_security_accept_fc(nd_dlms_security_ctx_t *ctx, uint32_t frame_counter,
                               int broadcast)
{
    if (ctx == NULL) {
        return -1;
    }

    uint32_t *last = broadcast ? &ctx->fc_rx_broadcast : &ctx->fc_rx_unicast;
    uint8_t *valid = broadcast ? &ctx->fc_rx_broadcast_valid
                               : &ctx->fc_rx_unicast_valid;

    if (*valid == 0) {
        *last = frame_counter;
        *valid = 1;
        return 0;
    }
    if (frame_counter <= *last) {
        return -1;
    }
    *last = frame_counter;
    return 0;
}

int nd_dlms_security_next_tx(nd_dlms_security_ctx_t *ctx, uint32_t *fc)
{
    if (ctx == NULL || fc == NULL || ctx->fc_tx >= UINT32_MAX) {
        return -1;
    }
    *fc = ctx->fc_tx;
    ctx->fc_tx++;
    return 0;
}

int nd_dlms_security_seal(const nd_crypto_port_t *crypto,
                          nd_dlms_security_ctx_t *security,
                          const uint8_t *plain, size_t plain_len,
                          uint8_t *out, size_t capacity, size_t *out_len)
{
    uint8_t header[ND_DLMS_SECURE_HEADER_BYTES];
    uint8_t iv[12];
    uint32_t frame_counter;

    if (crypto == NULL || crypto->aes_gcm_encrypt == NULL || security == NULL
        || out == NULL || out_len == NULL
        || (plain == NULL && plain_len != 0u)
        || plain_len > 0xFFFFu
        || capacity < plain_len + ND_DLMS_SECURE_OVERHEAD
        || nd_dlms_security_next_tx(security, &frame_counter) != 0) {
        return -1;
    }
    secure_header(header, frame_counter, plain_len);
    secure_iv(iv, security->server_system_title, header);
    memcpy(out, header, sizeof(header));
    if (crypto->aes_gcm_encrypt(
            crypto->ctx, security->guek, iv, sizeof(iv), header, sizeof(header),
            plain, plain_len, out + ND_DLMS_SECURE_HEADER_BYTES,
            out + ND_DLMS_SECURE_HEADER_BYTES + plain_len) != 0) {
        return -1;
    }
    *out_len = plain_len + ND_DLMS_SECURE_OVERHEAD;
    return 0;
}

int nd_dlms_security_open(const nd_crypto_port_t *crypto,
                          nd_dlms_security_ctx_t *security,
                          const uint8_t *frame, size_t frame_len,
                          uint8_t *plain, size_t capacity, size_t *plain_len,
                          uint32_t *frame_counter)
{
    uint8_t iv[12];
    uint32_t counter;
    size_t length;

    if (crypto == NULL || crypto->aes_gcm_decrypt == NULL || security == NULL
        || frame == NULL || plain_len == NULL || frame_counter == NULL
        || frame_len < ND_DLMS_SECURE_OVERHEAD
        || frame[0] != ND_DLMS_SECURE_MAGIC
        || frame[1] != ND_DLMS_SECURE_VERSION) {
        return -1;
    }
    counter = ((uint32_t)frame[2] << 24) | ((uint32_t)frame[3] << 16)
              | ((uint32_t)frame[4] << 8) | frame[5];
    length = ((size_t)frame[6] << 8) | frame[7];
    if (frame_len != length + ND_DLMS_SECURE_OVERHEAD || capacity < length
        || (plain == NULL && length != 0u)) {
        return -1;
    }
    secure_iv(iv, security->client_system_title, frame);
    if (crypto->aes_gcm_decrypt(
            crypto->ctx, security->guek, iv, sizeof(iv), frame,
            ND_DLMS_SECURE_HEADER_BYTES, frame + ND_DLMS_SECURE_HEADER_BYTES,
            length, plain,
            frame + ND_DLMS_SECURE_HEADER_BYTES + length) != 0) {
        return -1;
    }
    if (nd_dlms_security_accept_fc(security, counter, 0) != 0) {
        nd_secure_wipe(plain, length);
        return -1;
    }
    *frame_counter = counter;
    *plain_len = length;
    return 0;
}
