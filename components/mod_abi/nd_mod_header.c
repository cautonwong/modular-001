#include "components/mod_abi/nd_mod_header.h"

#include <string.h>

static nd_mod_result_t map_ota(nd_ota_verify_result_t result)
{
    switch (result) {
    case ND_OTA_VERIFY_OK:
        return ND_MOD_OK;
    case ND_OTA_VERIFY_ROLLBACK:
        return ND_MOD_ERR_ROLLBACK;
    case ND_OTA_VERIFY_LENGTH:
        return ND_MOD_ERR_LENGTH;
    case ND_OTA_VERIFY_DIGEST:
        return ND_MOD_ERR_DIGEST;
    case ND_OTA_VERIFY_SIGNATURE:
        return ND_MOD_ERR_SIGNATURE;
    case ND_OTA_VERIFY_HEADER:
    default:
        return ND_MOD_ERR_HEADER;
    }
}

nd_mod_result_t nd_mod_check_meta(const nd_mod_meta_t *meta,
                                  const nd_mod_slot_limits_t *limits,
                                  uint16_t host_abi_major,
                                  uint16_t host_abi_minor,
                                  uint32_t granted_caps)
{
    if (meta == NULL || limits == NULL) {
        return ND_MOD_ERR_HEADER;
    }
    if (meta->magic != ND_MOD_META_MAGIC) {
        return ND_MOD_ERR_HEADER;
    }
    /* Major must match exactly; a module built against a newer minor than the
     * host may call an entry slot the host does not have, so it is rejected.
     * The table is append-only, so an older minor is compatible. */
    if (meta->abi_major != host_abi_major) {
        return ND_MOD_ERR_ABI_MAJOR;
    }
    if (meta->abi_minor > host_abi_minor) {
        return ND_MOD_ERR_ABI_MINOR;
    }
    if (meta->required_flash_bytes > limits->flash_bytes) {
        return ND_MOD_ERR_FLASH;
    }
    if (meta->required_ram_bytes > limits->ram_bytes) {
        return ND_MOD_ERR_RAM;
    }
    if ((meta->capability_mask & ~granted_caps) != 0u) {
        return ND_MOD_ERR_ACL;
    }
    return ND_MOD_OK;
}

nd_mod_result_t nd_mod_verify_image(const nd_ota_verify_port_t *port,
                                    const void *image, size_t image_len,
                                    uint32_t current_counter,
                                    const nd_mod_slot_limits_t *limits,
                                    uint16_t host_abi_major,
                                    uint16_t host_abi_minor,
                                    uint32_t granted_caps)
{
    nd_mod_hdr_t header;
    const uint8_t *payload;
    size_t payload_len;
    nd_mod_result_t result;

    if (port == NULL || image == NULL || limits == NULL) {
        return ND_MOD_ERR_HEADER;
    }
    if (image_len < sizeof(nd_mod_hdr_t) || image_len > limits->flash_bytes) {
        return ND_MOD_ERR_LENGTH;
    }
    /* The API takes a byte pointer, so the header is copied into an aligned
     * local instead of casting the caller's buffer. */
    memcpy(&header, image, sizeof(header));    payload = (const uint8_t *)image + sizeof(nd_signed_hdr_t);
    payload_len = image_len - sizeof(nd_signed_hdr_t);
    result = map_ota(nd_ota_verify_image(port, (const uint8_t *)&header.envelope,
                                         sizeof(header.envelope), payload,
                                         payload_len, current_counter));
    if (result != ND_MOD_OK) {
        return result;
    }
    if (header.envelope.payload_len > limits->flash_bytes) {
        return ND_MOD_ERR_FLASH;
    }
    return nd_mod_check_meta(&header.meta, limits, host_abi_major,
                             host_abi_minor, granted_caps);
}
