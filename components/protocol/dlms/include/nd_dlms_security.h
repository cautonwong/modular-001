#ifndef ND_DLMS_SECURITY_H
#define ND_DLMS_SECURITY_H

#include <stddef.h>
#include <stdint.h>

/* Cardinality >= 2 protocol seam: the IDIS security implementation and the host
 * fakes in the DLMS tests. -fstack-usage: callees are those implementations only. */
typedef struct {
    void *ctx;
    int (*aes_gcm_encrypt)(void *ctx, const uint8_t key[16],
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *aad, size_t aad_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, uint8_t tag[16]);
    int (*aes_gcm_decrypt)(void *ctx, const uint8_t key[16],
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *aad, size_t aad_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, const uint8_t tag[16]);
    int (*sha256)(void *ctx, const uint8_t *in, size_t len, uint8_t out[32]);
    int (*ecdsa_verify)(void *ctx, const uint8_t *pub, size_t pub_len,
                        const uint8_t *hash, size_t hash_len,
                        const uint8_t *sig, size_t sig_len);
    int (*random)(void *ctx, uint8_t *out, size_t len);
    /* Optional: generate an ECDSA key pair and a PKCS#10 request. */
    int (*key_pair_generate)(void *ctx, uint8_t *public_key,
                             size_t *public_len);
    int (*certificate_request)(void *ctx, const uint8_t *public_key,
                               size_t public_len, uint8_t *request,
                               size_t *request_len);
} nd_crypto_port_t;

typedef struct {
    uint8_t policy;
    uint8_t suite;
    uint8_t guek[16];
    uint8_t gubk[16];
    uint8_t gak[16];
    uint8_t master[16];
    uint8_t client_system_title[8];
    uint8_t server_system_title[8];
    uint32_t fc_tx;
    uint32_t fc_rx_unicast;
    uint32_t fc_rx_broadcast;
    uint8_t fc_rx_unicast_valid;
    uint8_t fc_rx_broadcast_valid;
    uint8_t hls_secret[16];
} nd_dlms_security_ctx_t;

/* Prototype replay window. Returns 0 on accept, -1 on replay. */
int nd_dlms_security_accept_fc(nd_dlms_security_ctx_t *ctx, uint32_t frame_counter,
                               int broadcast);

/* Returns 0 and stores the next TX counter, or -1 once the counter is
 * exhausted. 0xFFFFFFFF is never handed out: a nonce that wraps or repeats
 * destroys the AES-GCM guarantee. */
int nd_dlms_security_next_tx(nd_dlms_security_ctx_t *ctx,
                             uint32_t *frame_counter);

/* Protected APDU envelope: magic/version, big-endian frame counter, payload
 * length, AES-GCM ciphertext and its 16-byte authentication tag (MAC). The
 * 8-byte header is authenticated as AAD. seal allocates the next TX counter
 * and uses the server system title; open authenticates with the client system
 * title and enforces the unicast replay window before returning. Both
 * operations call the injected crypto port and never embed a key. */
#define ND_DLMS_SECURE_HEADER_BYTES 8u
#define ND_DLMS_SECURE_TAG_BYTES 16u
#define ND_DLMS_SECURE_OVERHEAD (ND_DLMS_SECURE_HEADER_BYTES + ND_DLMS_SECURE_TAG_BYTES)

int nd_dlms_security_seal(const nd_crypto_port_t *crypto,
                          nd_dlms_security_ctx_t *security,
                          const uint8_t *plain, size_t plain_len,
                          uint8_t *out, size_t capacity, size_t *out_len);
int nd_dlms_security_open(const nd_crypto_port_t *crypto,
                          nd_dlms_security_ctx_t *security,
                          const uint8_t *frame, size_t frame_len,
                          uint8_t *plain, size_t capacity, size_t *plain_len,
                          uint32_t *frame_counter);

#endif
