#ifndef ND_STORAGE_OTA_SLOTS_ND_OTA_SLOTS_H
#define ND_STORAGE_OTA_SLOTS_ND_OTA_SLOTS_H

#include <stdint.h>

#define ND_OTA_SLOTS_MAGIC 0x4E444F54u
#define ND_OTA_SLOTS_VERSION 1u
#define ND_OTA_SLOTS_BYTES 64u
#define ND_OTA_SLOT_COUNT 2u
#define ND_OTA_NO_SLOT 0xFFu
#define ND_OTA_MAX_ATTEMPTS_LIMIT 8u

typedef enum {
    ND_OTA_SLOT_EMPTY = 0u,
    ND_OTA_SLOT_CANDIDATE = 1u,
    ND_OTA_SLOT_PENDING_TEST = 2u,
    ND_OTA_SLOT_CONFIRMED = 3u,
    ND_OTA_SLOT_REVERTED = 4u
} nd_ota_slot_state_t;

typedef union {
    uint64_t align;
    uint8_t bytes[96u];
} nd_ota_slots_storage_t;

typedef struct nd_ota_slots nd_ota_slots_t;

nd_ota_slots_t *nd_ota_slots_init(nd_ota_slots_storage_t *storage);
int nd_ota_slots_stage(nd_ota_slots_t *ctx, uint8_t slot, uint32_t version,
                       uint32_t security_counter, uint32_t image_crc32);
int nd_ota_slots_request_test(nd_ota_slots_t *ctx, uint8_t max_boot_attempts);
int nd_ota_slots_boot_select(nd_ota_slots_t *ctx);
int nd_ota_slots_confirm(nd_ota_slots_t *ctx);
int nd_ota_slots_encode(const nd_ota_slots_t *ctx,
                        uint8_t out[ND_OTA_SLOTS_BYTES]);
nd_ota_slots_t *nd_ota_slots_decode(nd_ota_slots_storage_t *storage,
                                    const uint8_t in[ND_OTA_SLOTS_BYTES]);

int nd_ota_slots_active_slot(const nd_ota_slots_t *ctx);
int nd_ota_slots_confirmed_slot(const nd_ota_slots_t *ctx);
int nd_ota_slots_test_slot(const nd_ota_slots_t *ctx);
uint32_t nd_ota_slots_confirmed_security_counter(const nd_ota_slots_t *ctx);
int nd_ota_slots_slot_info(const nd_ota_slots_t *ctx, uint8_t slot,
                           uint32_t *version, uint32_t *security_counter,
                           uint32_t *image_crc32, uint8_t *state);

#endif
