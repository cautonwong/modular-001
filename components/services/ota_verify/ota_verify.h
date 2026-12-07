#ifndef ND_SERVICES_OTA_VERIFY_H
#define ND_SERVICES_OTA_VERIFY_H

#include <stddef.h>
#include <stdint.h>

/* A/B bootloader signed-image contract. The image starts with this fixed
 * header followed by exactly payload_len bytes. Integer fields are stored
 * little-endian, the native byte order of the Cortex-M0 targets; the
 * Ed25519 signature covers the first 48 bytes of the header (magic through
 * payload_sha256), so the payload is anchored by its SHA-256 digest. The
 * verifier is injected as a static-link port: the product and the model
 * fixture bind components/security/ed25519, while framing tests may bind a
 * recorded vector. */

#define ND_OTA_HDR_MAGIC 0x3141544Fu /* "OTA1" little-endian */
#define ND_OTA_FORMAT_VERSION 1u
#define ND_OTA_SHA256_LEN 32u
#define ND_OTA_SIGNATURE_LEN 64u
#define ND_OTA_PUBLIC_KEY_LEN 32u
#define ND_OTA_SIGNED_PREFIX_LEN 48u

typedef struct {
    uint32_t magic;
    uint32_t format_ver;
    uint32_t anti_rollback_counter;
    uint32_t payload_len;
    uint8_t payload_sha256[ND_OTA_SHA256_LEN];
    uint8_t ed25519_sig[ND_OTA_SIGNATURE_LEN];
} nd_signed_hdr_t;

_Static_assert(sizeof(nd_signed_hdr_t) == 112u,
               "signed header size is part of the image contract");
_Static_assert(offsetof(nd_signed_hdr_t, magic) == 0u,
               "signed header magic offset");
_Static_assert(offsetof(nd_signed_hdr_t, format_ver) == 4u,
               "signed header format version offset");
_Static_assert(offsetof(nd_signed_hdr_t, anti_rollback_counter) == 8u,
               "signed header rollback counter offset");
_Static_assert(offsetof(nd_signed_hdr_t, payload_len) == 12u,
               "signed header payload length offset");
_Static_assert(offsetof(nd_signed_hdr_t, payload_sha256) == 16u,
               "signed header digest offset");
_Static_assert(offsetof(nd_signed_hdr_t, ed25519_sig) == 48u,
               "signed header signature offset");

typedef enum {
    ND_OTA_VERIFY_OK = 0,
    ND_OTA_VERIFY_HEADER = -1,    /* bad arguments, magic or format version */
    ND_OTA_VERIFY_ROLLBACK = -2,  /* counter went backwards */
    ND_OTA_VERIFY_LENGTH = -3,    /* payload length mismatch or overflow */
    ND_OTA_VERIFY_DIGEST = -4,    /* payload SHA-256 mismatch */
    ND_OTA_VERIFY_SIGNATURE = -5  /* injected Ed25519 check rejected */
} nd_ota_verify_result_t;

/* Return 1 when signature over message verifies under public_key, else 0. */
typedef int (*nd_ota_ed25519_verify_fn)(
    void *ctx, const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
    const uint8_t signature[ND_OTA_SIGNATURE_LEN], const uint8_t *message,
    size_t message_len);

/* Single-method verification seam (1 <= 8). The product binds its Ed25519
 * verify callback at composition; the host fixture in
 * tests/unit/test_ota_verify.c links the same prototype. -fstack-usage:
 * callees are those implementations only. */
typedef struct {
    nd_ota_ed25519_verify_fn verify;
    void *ctx;
    const uint8_t *public_key;
} nd_ota_verify_port_t;

/* Verify one A/B image against the currently installed rollback counter.
 * header_len may cover the whole image; only the fixed header is read.
 * Pure C11, no dynamic allocation, no writes outside caller memory. */
nd_ota_verify_result_t nd_ota_verify_image(const nd_ota_verify_port_t *port,
                                           const uint8_t *header,
                                           size_t header_len,
                                           const uint8_t *payload,
                                           size_t payload_len,
                                           uint32_t current_counter);

#endif
