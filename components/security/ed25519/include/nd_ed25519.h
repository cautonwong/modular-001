#ifndef ND_SECURITY_ED25519_INCLUDE_ND_ED25519_H
#define ND_SECURITY_ED25519_INCLUDE_ND_ED25519_H

#include <stddef.h>
#include <stdint.h>

/* RFC 8032 Ed25519 verification. Pure C11, no heap, no writable globals.
 * Returns 0 when the signature verifies and -1 otherwise (fail closed).
 * The final 32-byte comparison is constant-time; every input is public
 * signature data, so the scalar multiplication itself may branch. The
 * verifier also rejects a non-canonical S >= L (RFC 8032 section 5.1.7). */
int nd_ed25519_verify(const uint8_t pk[32], const uint8_t sig[64],
                      const uint8_t *msg, size_t msg_len);

/* Thin nd_ota_ed25519_verify_fn adapter: 1 when valid, 0 otherwise. The
 * composition root binds this to nd_ota_verify_port_t.verify so the OTA,
 * module-header and model-asset paths share one verifier. */
int nd_ed25519_ota_verify(void *ctx, const uint8_t public_key[32],
                          const uint8_t signature[64], const uint8_t *message,
                          size_t message_len);

#endif
