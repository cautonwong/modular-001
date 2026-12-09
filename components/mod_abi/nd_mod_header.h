#ifndef ND_MOD_ABI_ND_MOD_ERR_HEADER_H
#define ND_MOD_ABI_ND_MOD_ERR_HEADER_H

#include <stddef.h>
#include <stdint.h>

#include "components/mod_abi/nd_mod_abi.h"
#include "components/services/ota_verify/ota_verify.h"

/* Signed module/partition image. The 112-byte OTA envelope carries the
 * Ed25519 signature, anti-rollback counter, payload digest and payload
 * length; the module metadata is the first payload bytes, so the digest in
 * the signed prefix anchors abi_major/abi_minor, slot sizes and the requested
 * Capability ACL mask. The on-flash layout is envelope followed by metadata
 * followed by the module body. */
#define ND_MOD_META_MAGIC 0x4D444F4Du /* "MODM" little-endian */

typedef struct {
    uint32_t magic;
    uint16_t abi_major;
    uint16_t abi_minor;
    uint32_t required_flash_bytes;
    uint32_t required_ram_bytes;
    uint32_t capability_mask; /* requested Capability ACL bits */
} nd_mod_meta_t;

_Static_assert(sizeof(nd_mod_meta_t) == 20u,
               "module metadata size is part of the image contract");
_Static_assert(offsetof(nd_mod_meta_t, magic) == 0u, "meta magic offset");
_Static_assert(offsetof(nd_mod_meta_t, abi_major) == 4u, "meta ABI major offset");
_Static_assert(offsetof(nd_mod_meta_t, abi_minor) == 6u, "meta ABI minor offset");
_Static_assert(offsetof(nd_mod_meta_t, required_flash_bytes) == 8u,
               "meta flash size offset");
_Static_assert(offsetof(nd_mod_meta_t, required_ram_bytes) == 12u,
               "meta RAM size offset");
_Static_assert(offsetof(nd_mod_meta_t, capability_mask) == 16u,
               "meta ACL mask offset");

typedef struct {
    nd_signed_hdr_t envelope;
    nd_mod_meta_t meta; /* first payload bytes, already covered by the digest */
} nd_mod_hdr_t;

_Static_assert(sizeof(nd_mod_hdr_t)
                   == sizeof(nd_signed_hdr_t) + sizeof(nd_mod_meta_t),
               "module header is envelope plus metadata with no padding");
_Static_assert(offsetof(nd_mod_hdr_t, meta) == sizeof(nd_signed_hdr_t),
               "metadata starts at the first payload byte");

/* Slot capacity the image must fit before it is relocated. */
typedef struct {
    uint32_t flash_bytes;
    uint32_t ram_bytes;
} nd_mod_slot_limits_t;

typedef enum {
    ND_MOD_OK = 0,
    ND_MOD_ERR_HEADER = -1,    /* arguments, magic, format or metadata magic */
    ND_MOD_ERR_ROLLBACK = -2,  /* counter went backwards */
    ND_MOD_ERR_LENGTH = -3,    /* image or payload length mismatch/overflow */
    ND_MOD_ERR_DIGEST = -4,    /* payload SHA-256 mismatch */
    ND_MOD_ERR_SIGNATURE = -5, /* injected Ed25519 check rejected */
    ND_MOD_ERR_ABI_MAJOR = -6, /* module ABI major differs from the host */
    ND_MOD_ERR_ABI_MINOR = -7, /* module needs a newer ABI minor than the host */
    ND_MOD_ERR_FLASH = -8,     /* required flash bytes exceed the slot */
    ND_MOD_ERR_RAM = -9,       /* required RAM bytes exceed the slot */
    ND_MOD_ERR_ACL = -10       /* requested capability is not granted */
} nd_mod_result_t;

/* Check the signed-adjacent metadata against host compatibility, slot
 * capacity and the granted Capability ACL. Pure and allocation-free, so the
 * CBMC harness can prove every rejection branch in isolation. */
nd_mod_result_t nd_mod_check_meta(const nd_mod_meta_t *meta,
                                  const nd_mod_slot_limits_t *limits,
                                  uint16_t host_abi_major,
                                  uint16_t host_abi_minor,
                                  uint32_t granted_caps);

/* Verify one complete module image: Ed25519 signature, payload digest,
 * anti-rollback counter and length via components/services/ota_verify, then
 * the ABI, slot and ACL metadata. Nothing is relocated before this returns
 * ND_MOD_OK. */
nd_mod_result_t nd_mod_verify_image(const nd_ota_verify_port_t *port,
                                    const void *image, size_t image_len,
                                    uint32_t current_counter,
                                    const nd_mod_slot_limits_t *limits,
                                    uint16_t host_abi_major,
                                    uint16_t host_abi_minor,
                                    uint32_t granted_caps);

#endif /* ND_MOD_ABI_ND_MOD_ERR_HEADER_H */
