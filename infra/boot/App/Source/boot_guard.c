#include "boot_guard.h"

#include <string.h>

/* Boot-local declarations of the shared OTA verifier and Ed25519 adapter.
 * The contract layout follows components/services/ota_verify/ota_verify.h;
 * the bootloader links those two sources directly and stays free of
 * application and component include dependencies. */
typedef int (*boot_ed25519_verify_fn)(
    void *ctx, const uint8_t public_key[32], const uint8_t signature[64],
    const uint8_t *message, size_t message_len);

typedef enum
{
    BOOT_OTA_VERIFY_OK = 0,
    BOOT_OTA_VERIFY_HEADER = -1,
    BOOT_OTA_VERIFY_ROLLBACK = -2,
    BOOT_OTA_VERIFY_LENGTH = -3,
    BOOT_OTA_VERIFY_DIGEST = -4,
    BOOT_OTA_VERIFY_SIGNATURE = -5
} boot_ota_verify_result_t;

typedef struct
{
    boot_ed25519_verify_fn verify;
    void *ctx;
    const uint8_t *public_key;
} boot_ota_verify_port_t;

boot_ota_verify_result_t nd_ota_verify_image(
    const boot_ota_verify_port_t *port, const uint8_t *header,
    size_t header_len, const uint8_t *payload, size_t payload_len,
    uint32_t current_counter);
int nd_ed25519_ota_verify(void *ctx, const uint8_t public_key[32],
                          const uint8_t signature[64], const uint8_t *message,
                          size_t message_len);

#define BOOT_RECORD_MAGIC 0x47554152u
#define BOOT_RECORD_VERSION 1u
#define BOOT_OTA_MAGIC 0x3141544Fu
#define BOOT_OTA_FORMAT_VERSION 1u
#define BOOT_BACKUP_CHUNK 4096u
#define BOOT_RESTORE_CHUNK 256u

typedef struct
{
    uint32_t magic;
    uint32_t format_ver;
    uint32_t anti_rollback_counter;
    uint32_t payload_len;
    uint8_t payload_sha256[32];
    uint8_t ed25519_sig[64];
} boot_signed_header_t;

#ifndef BOOT_PUBLIC_KEY_BYTES
#define BOOT_PUBLIC_KEY_BYTES \
    { 0x42, 0x56, 0x12, 0x0f, 0x9f, 0xb0, 0x18, 0xbc, \
      0x87, 0x57, 0x04, 0x20, 0x14, 0x4d, 0x04, 0x0c, \
      0x1b, 0xa2, 0x3f, 0xdd, 0xc5, 0xd6, 0x4e, 0xfe, \
      0x1f, 0x6f, 0xea, 0x76, 0x84, 0xf0, 0x7b, 0x33 }
#define BOOT_PUBLIC_KEY_IS_TEST_VECTOR 1
#else
#define BOOT_PUBLIC_KEY_IS_TEST_VECTOR 0
#endif

#if defined(BOOT_PRODUCTION_BUILD) && BOOT_PUBLIC_KEY_IS_TEST_VECTOR
#error "BOOT_PUBLIC_KEY_BYTES must be provisioned for production boot images"
#endif
#if BOOT_PUBLIC_KEY_IS_TEST_VECTOR && !defined(BOOT_ALLOW_TEST_PUBLIC_KEY)
#pragma message("boot_guard: BOOT_PUBLIC_KEY_BYTES is the repository test vector; override for production")
#endif

static const uint8_t boot_public_key[32] = BOOT_PUBLIC_KEY_BYTES;

static uint32_t boot_crc32(const uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;

    for (i = 0; i < length; i++)
    {
        uint32_t bit;
        crc ^= (uint32_t)data[i];
        for (bit = 0; bit < 8u; bit++)
        {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
        }
    }
    return ~crc;
}

static void boot_record_defaults(boot_attempt_record_t *record)
{
    memset(record, 0, sizeof(*record));
    record->magic = BOOT_RECORD_MAGIC;
    record->version = BOOT_RECORD_VERSION;
    record->max_attempts = BOOT_ATTEMPT_MAX;
}

static int boot_record_save(const boot_guard_port_t *port,
                            const boot_attempt_record_t *record)
{
    uint8_t raw[BOOT_ATTEMPT_RECORD_SIZE];
    boot_attempt_record_t stored = *record;

    if (port == NULL || port->eeprom_write == NULL)
    {
        return -1;
    }
    stored.magic = BOOT_RECORD_MAGIC;
    stored.version = BOOT_RECORD_VERSION;
    if (stored.max_attempts == 0u || stored.max_attempts > 16u)
    {
        stored.max_attempts = BOOT_ATTEMPT_MAX;
    }
    stored.crc32 = 0u;
    stored.crc32 = boot_crc32((const uint8_t *)&stored,
                              sizeof(stored) - sizeof(stored.crc32));
    memcpy(raw, &stored, sizeof(raw));
    return port->eeprom_write(port->ctx, BOOT_ATTEMPT_EEADDR, raw,
                              (uint32_t)sizeof(raw));
}

static int boot_record_load(const boot_guard_port_t *port,
                            boot_attempt_record_t *record)
{
    uint8_t raw[BOOT_ATTEMPT_RECORD_SIZE];
    boot_attempt_record_t stored;
    uint32_t crc;

    boot_record_defaults(record);
    if (port == NULL || port->eeprom_read == NULL)
    {
        return -1;
    }
    if (port->eeprom_read(port->ctx, BOOT_ATTEMPT_EEADDR, raw,
                          (uint32_t)sizeof(raw)) != 0)
    {
        return -1;
    }
    memcpy(&stored, raw, sizeof(stored));
    crc = boot_crc32((const uint8_t *)&stored,
                     sizeof(stored) - sizeof(stored.crc32));
    if (stored.magic != BOOT_RECORD_MAGIC
        || stored.version != BOOT_RECORD_VERSION
        || stored.max_attempts == 0u || stored.max_attempts > 16u
        || stored.crc32 != crc)
    {
        return -1;
    }
    *record = stored;
    return 0;
}

static int boot_verify_signature(void *ctx, const uint8_t public_key[32],
                                 const uint8_t signature[64],
                                 const uint8_t *message, size_t message_len)
{
    const boot_guard_port_t *port = (const boot_guard_port_t *)ctx;

    if (nd_ed25519_ota_verify(NULL, public_key, signature, message,
                              message_len) == 1)
    {
        return 1;
    }
    if (port != NULL && port->esam_verify != NULL
        && port->esam_verify(port->ctx, public_key, signature, message,
                             message_len) == 1)
    {
        return 1;
    }
    return 0;
}

typedef struct
{
    uint32_t anti_rollback_counter;
    uint32_t payload_len;
} boot_image_info_t;

static int boot_verify_image(const boot_guard_port_t *port, uint32_t app_addr,
                             uint32_t app_capacity, uint32_t current_counter,
                             boot_image_info_t *info)
{
    boot_signed_header_t header;
    boot_ota_verify_port_t verify_port;
    const uint8_t *base;
    const uint8_t *payload;
    boot_ota_verify_result_t result;

    if (port == NULL || port->app_map == NULL
        || app_capacity < BOOT_SIGNED_HEADER_SIZE)
    {
        return -1;
    }
    base = port->app_map(port->ctx, app_addr, BOOT_SIGNED_HEADER_SIZE);
    if (base == NULL)
    {
        return -1;
    }
    memcpy(&header, base, sizeof(header));
    if (header.magic != BOOT_OTA_MAGIC
        || header.format_ver != BOOT_OTA_FORMAT_VERSION
        || header.payload_len > app_capacity - BOOT_SIGNED_HEADER_SIZE)
    {
        return -1;
    }
    payload = port->app_map(port->ctx, app_addr + BOOT_SIGNED_HEADER_SIZE,
                            header.payload_len);
    if (payload == NULL && header.payload_len != 0u)
    {
        return -1;
    }
    verify_port.verify = boot_verify_signature;
    verify_port.ctx = (void *)port;
    verify_port.public_key = boot_public_key;
    result = nd_ota_verify_image(&verify_port, base, BOOT_SIGNED_HEADER_SIZE,
                                 payload, header.payload_len, current_counter);
    if (result != BOOT_OTA_VERIFY_OK)
    {
        return -1;
    }
    info->anti_rollback_counter = header.anti_rollback_counter;
    info->payload_len = header.payload_len;
    return 0;
}

static int boot_backup_copy(const boot_guard_port_t *port, uint32_t app_addr,
                            uint32_t total_size)
{
    uint32_t offset = 0u;

    if (port->flash_write == NULL || port->app_map == NULL)
    {
        return -1;
    }
    while (offset < total_size)
    {
        uint32_t chunk = total_size - offset;
        const uint8_t *source;

        if (chunk > BOOT_BACKUP_CHUNK)
        {
            chunk = BOOT_BACKUP_CHUNK;
        }
        source = port->app_map(port->ctx, app_addr + offset, chunk);
        if (source == NULL)
        {
            return -1;
        }
        if (port->flash_write(port->ctx, BOOT_BACKUP_FLASH_ADDR + offset,
                              source, chunk) != 0)
        {
            return -1;
        }
        offset += chunk;
    }
    return 0;
}

static int boot_restore_backup(const boot_guard_port_t *port, uint32_t app_addr,
                               uint32_t app_capacity,
                               boot_image_info_t *info)
{
    boot_signed_header_t header;
    uint8_t buffer[BOOT_RESTORE_CHUNK];
    uint32_t total_size;
    uint32_t offset = 0u;

    if (port->flash_read == NULL || port->app_erase == NULL
        || port->app_program == NULL)
    {
        return -1;
    }
    if (port->flash_read(port->ctx, BOOT_BACKUP_FLASH_ADDR,
                         (uint8_t *)&header, (uint32_t)sizeof(header)) != 0)
    {
        return -1;
    }
    if (header.magic != BOOT_OTA_MAGIC
        || header.format_ver != BOOT_OTA_FORMAT_VERSION
        || header.payload_len
           > app_capacity - BOOT_SIGNED_HEADER_SIZE)
    {
        return -1;
    }
    total_size = BOOT_SIGNED_HEADER_SIZE + header.payload_len;
    if (port->app_erase(port->ctx, app_addr, total_size) != 0)
    {
        return -1;
    }
    while (offset < total_size)
    {
        uint32_t chunk = total_size - offset;

        if (chunk > sizeof(buffer))
        {
            chunk = (uint32_t)sizeof(buffer);
        }
        if (port->flash_read(port->ctx, BOOT_BACKUP_FLASH_ADDR + offset,
                             buffer, chunk) != 0)
        {
            return -1;
        }
        if (port->app_program(port->ctx, app_addr + offset, buffer, chunk)
            != 0)
        {
            return -1;
        }
        offset += chunk;
    }
    if (boot_verify_image(port, app_addr, app_capacity, 0u, info) != 0)
    {
        return -1;
    }
    return 0;
}

int boot_guard_prepare_update(const boot_guard_port_t *port, uint32_t app_addr,
                              uint32_t app_capacity)
{
    boot_attempt_record_t record;
    boot_image_info_t info;

    if (boot_record_load(port, &record) != 0)
    {
        boot_record_defaults(&record);
    }
    if (boot_verify_image(port, app_addr, app_capacity,
                          record.anti_rollback_counter, &info) == 0)
    {
        if (boot_backup_copy(port, app_addr,
                             BOOT_SIGNED_HEADER_SIZE + info.payload_len) != 0)
        {
            return -1;
        }
        record.backup_valid = 1u;
    }
    record.boot_attempt_counter = 0u;
    return boot_record_save(port, &record);
}

int boot_guard_commit_update(const boot_guard_port_t *port, uint32_t app_addr,
                             uint32_t app_capacity, uint32_t image_size)
{
    boot_attempt_record_t record;
    boot_image_info_t info;

    if (image_size < BOOT_SIGNED_HEADER_SIZE
        || boot_record_load(port, &record) != 0)
    {
        return -1;
    }
    if (boot_verify_image(port, app_addr, app_capacity,
                          record.anti_rollback_counter, &info) != 0)
    {
        return -1;
    }
    if (BOOT_SIGNED_HEADER_SIZE + info.payload_len != image_size)
    {
        return -1;
    }
    record.anti_rollback_counter = info.anti_rollback_counter;
    record.boot_attempt_counter = 0u;
    record.confirmed = 0u;
    return boot_record_save(port, &record);
}

int boot_guard_abort_update(const boot_guard_port_t *port, uint32_t app_addr,
                            uint32_t app_capacity)
{
    boot_attempt_record_t record;
    boot_image_info_t info;

    if (boot_record_load(port, &record) != 0)
    {
        boot_record_defaults(&record);
    }
    if (record.boot_attempt_counter < 0xFFFFFFFFu)
    {
        record.boot_attempt_counter++;
    }
    (void)boot_record_save(port, &record);
    if (record.backup_valid != 0u
        && boot_restore_backup(port, app_addr, app_capacity, &info) == 0)
    {
        record.anti_rollback_counter = info.anti_rollback_counter;
        record.boot_attempt_counter = 0u;
        record.confirmed = 1u;
        return boot_record_save(port, &record);
    }
    return -1;
}

int boot_guard_confirm_boot(const boot_guard_port_t *port)
{
    boot_attempt_record_t record;

    if (boot_record_load(port, &record) != 0)
    {
        return -1;
    }
    record.boot_attempt_counter = 0u;
    record.confirmed = 1u;
    return boot_record_save(port, &record);
}

int boot_guard_boot(const boot_guard_port_t *port, uint32_t app_addr,
                    uint32_t app_capacity, uint32_t *payload_addr,
                    uint32_t *image_size)
{
    boot_attempt_record_t record;
    boot_image_info_t info;

    if (payload_addr == NULL || image_size == NULL)
    {
        return -1;
    }
    if (boot_record_load(port, &record) != 0)
    {
        boot_record_defaults(&record);
        (void)boot_record_save(port, &record);
    }
    if (boot_verify_image(port, app_addr, app_capacity,
                          record.anti_rollback_counter, &info) == 0)
    {
        int changed = 0;

        if (record.anti_rollback_counter != info.anti_rollback_counter)
        {
            record.anti_rollback_counter = info.anti_rollback_counter;
            changed = 1;
        }
        if (record.confirmed != 0u)
        {
            if (record.boot_attempt_counter != 0u)
            {
                record.boot_attempt_counter = 0u;
                changed = 1;
            }
            if (changed != 0 && boot_record_save(port, &record) != 0)
            {
                return -1;
            }
            *payload_addr = app_addr + BOOT_SIGNED_HEADER_SIZE;
            *image_size = BOOT_SIGNED_HEADER_SIZE + info.payload_len;
            return 0;
        }
        if (record.boot_attempt_counter < 0xFFFFFFFFu)
        {
            record.boot_attempt_counter++;
        }
        if (record.boot_attempt_counter < record.max_attempts)
        {
            if (boot_record_save(port, &record) != 0)
            {
                return -1;
            }
            *payload_addr = app_addr + BOOT_SIGNED_HEADER_SIZE;
            *image_size = BOOT_SIGNED_HEADER_SIZE + info.payload_len;
            return 0;
        }
        if (record.backup_valid != 0u
            && boot_restore_backup(port, app_addr, app_capacity, &info) == 0)
        {
            record.boot_attempt_counter = 0u;
            record.confirmed = 1u;
            record.anti_rollback_counter = info.anti_rollback_counter;
            if (boot_record_save(port, &record) != 0)
            {
                return -1;
            }
            *payload_addr = app_addr + BOOT_SIGNED_HEADER_SIZE;
            *image_size = BOOT_SIGNED_HEADER_SIZE + info.payload_len;
            return 0;
        }
        record.confirmed = 0u;
        (void)boot_record_save(port, &record);
        return -1;
    }
    if (record.boot_attempt_counter < 0xFFFFFFFFu)
    {
        record.boot_attempt_counter++;
    }
    if (record.boot_attempt_counter >= record.max_attempts)
    {
        (void)boot_record_save(port, &record);
        if (record.backup_valid != 0u
            && boot_restore_backup(port, app_addr, app_capacity, &info) == 0)
        {
            record.boot_attempt_counter = 0u;
            record.confirmed = 1u;
            record.anti_rollback_counter = info.anti_rollback_counter;
            if (boot_record_save(port, &record) != 0)
            {
                return -1;
            }
            *payload_addr = app_addr + BOOT_SIGNED_HEADER_SIZE;
            *image_size = BOOT_SIGNED_HEADER_SIZE + info.payload_len;
            return 0;
        }
    }
    else
    {
        (void)boot_record_save(port, &record);
    }
    return -1;
}
