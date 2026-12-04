/*
 * Bounded proof for the module ABI gate.
 *
 * `nd_mod_check_meta` is pure, so CBMC enumerates every metadata/limit/
 * capability combination and proves each rejection branch returns its own
 * contract code and an accepted table satisfies every bound. The generated
 * nd_mod_ptr_in_slot is proven to reject underflow and overlong ranges and to
 * accept only ranges whose offset arithmetic cannot overflow. The
 * nd_mod_verify_image null/short-image guards are proven before any crypto
 * path (the OTA whole-image hash is covered by formal/cbmc/ota_header.c).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/mod_abi/nd_mod_abi.h"
#include "components/mod_abi/nd_mod_header.h"

static int accept_signature(void *ctx,
                            const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                            const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                            const uint8_t *message, size_t message_len)
{
    (void)ctx;
    (void)public_key;
    (void)signature;
    (void)message;
    (void)message_len;
    return 1;
}

int main(void)
{
    nd_mod_meta_t meta;
    nd_mod_slot_limits_t limits;
    nd_mod_result_t result;
    uint16_t host_major;
    uint16_t host_minor;
    uint32_t granted;
    uintptr_t base;
    uintptr_t ptr;
    size_t size;
    size_t len;
    uint8_t image[sizeof(nd_mod_hdr_t)];
    nd_ota_verify_port_t port;

    /* --- metadata gate --- */
    result = nd_mod_check_meta(&meta, &limits, host_major, host_minor, granted);
    __CPROVER_assert(result >= ND_MOD_ERR_ACL && result <= ND_MOD_OK,
                     "metadata gate returns a contract code");
    if (meta.magic != ND_MOD_META_MAGIC) {
        __CPROVER_assert(result == ND_MOD_ERR_HEADER,
                         "bad metadata magic is rejected");
    }
    if (meta.magic == ND_MOD_META_MAGIC && meta.abi_major != host_major) {
        __CPROVER_assert(result == ND_MOD_ERR_ABI_MAJOR,
                         "ABI major mismatch is rejected");
    }
    if (meta.magic == ND_MOD_META_MAGIC && meta.abi_major == host_major
        && meta.abi_minor > host_minor) {
        __CPROVER_assert(result == ND_MOD_ERR_ABI_MINOR,
                         "newer ABI minor is rejected");
    }
    if (meta.magic == ND_MOD_META_MAGIC && meta.abi_major == host_major
        && meta.abi_minor <= host_minor
        && meta.required_flash_bytes > limits.flash_bytes) {
        __CPROVER_assert(result == ND_MOD_ERR_FLASH,
                         "oversized flash requirement is rejected");
    }
    if (meta.magic == ND_MOD_META_MAGIC && meta.abi_major == host_major
        && meta.abi_minor <= host_minor
        && meta.required_flash_bytes <= limits.flash_bytes
        && meta.required_ram_bytes > limits.ram_bytes) {
        __CPROVER_assert(result == ND_MOD_ERR_RAM,
                         "oversized RAM requirement is rejected");
    }
    if (meta.magic == ND_MOD_META_MAGIC && meta.abi_major == host_major
        && meta.abi_minor <= host_minor
        && meta.required_flash_bytes <= limits.flash_bytes
        && meta.required_ram_bytes <= limits.ram_bytes) {
        if ((meta.capability_mask & ~granted) != 0u) {
            __CPROVER_assert(result == ND_MOD_ERR_ACL,
                             "ungranted capability is rejected");
        } else {
            __CPROVER_assert(result == ND_MOD_OK,
                             "compatible metadata is accepted");
        }
    }
    __CPROVER_assert(nd_mod_check_meta(NULL, &limits, host_major, host_minor,
                                       granted) == ND_MOD_ERR_HEADER,
                     "null metadata is rejected");
    __CPROVER_assert(nd_mod_check_meta(&meta, NULL, host_major, host_minor,
                                       granted) == ND_MOD_ERR_HEADER,
                     "null slot limits are rejected");

    /* --- pointer bounds --- */
    if (nd_mod_ptr_in_slot(base, size, ptr, len)) {
        __CPROVER_assert(ptr >= base, "accepted pointer is not below the slot");
        __CPROVER_assert(len <= size,
                         "accepted length is not longer than the slot");
        __CPROVER_assert(ptr - base <= size - len,
                         "accepted range stays inside the slot");
        __CPROVER_assert((ptr - base) + len <= size,
                         "accepted offset arithmetic cannot overflow");
    }
    if (ptr < base) {
        __CPROVER_assert(!nd_mod_ptr_in_slot(base, size, ptr, len),
                         "underflowing pointer is rejected");
    }
    if (len > size) {
        __CPROVER_assert(!nd_mod_ptr_in_slot(base, size, ptr, len),
                         "overlong range is rejected");
    }
    if (size != 0u && ptr == base && len == size) {
        __CPROVER_assert(nd_mod_ptr_in_slot(base, size, ptr, len),
                         "a full-slot range is accepted");
    }

    /* --- verify-image guards before any crypto path --- */
    port.verify = accept_signature;
    port.ctx = NULL;
    port.public_key = image;
    memset(image, 0, sizeof(image));
    __CPROVER_assert(nd_mod_verify_image(NULL, image, sizeof(image), 0u,
                                         &limits, host_major, host_minor,
                                         granted) == ND_MOD_ERR_HEADER,
                     "null verify port is rejected");
    __CPROVER_assert(nd_mod_verify_image(&port, image,
                                         sizeof(nd_signed_hdr_t) - 1u, 0u,
                                         &limits, host_major, host_minor,
                                         granted) == ND_MOD_ERR_LENGTH,
                     "short image is rejected before crypto");
    return 0;
}
