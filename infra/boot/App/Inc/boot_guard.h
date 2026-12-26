#ifndef BOOT_GUARD_H
#define BOOT_GUARD_H

#include <stddef.h>
#include <stdint.h>

#define BOOT_SIGNED_HEADER_SIZE 112u
#define BOOT_APP_START_ADDR 0x00006000u
#define BOOT_APP_FLASH_END 0x00040000u
#define BOOT_APP_CAPACITY (BOOT_APP_FLASH_END - BOOT_APP_START_ADDR)
#define BOOT_BACKUP_FLASH_ADDR 0x00100000u
#define BOOT_ATTEMPT_EEADDR 0xFE00u
#define BOOT_ATTEMPT_RECORD_SIZE 32u
#define BOOT_ATTEMPT_MAX 3u

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t boot_attempt_counter;
    uint32_t max_attempts;
    uint32_t anti_rollback_counter;
    uint32_t backup_valid;
    uint32_t confirmed;
    uint32_t crc32;
} boot_attempt_record_t;

typedef struct
{
    int (*eeprom_read)(void *ctx, uint32_t addr, uint8_t *data, uint32_t len);
    int (*eeprom_write)(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len);
    int (*flash_read)(void *ctx, uint32_t addr, uint8_t *data, uint32_t len);
    int (*flash_write)(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len);
    const uint8_t *(*app_map)(void *ctx, uint32_t addr, uint32_t len);
    int (*app_erase)(void *ctx, uint32_t addr, uint32_t len);
    int (*app_program)(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len);
    int (*esam_verify)(void *ctx, const uint8_t public_key[32],
                       const uint8_t signature[64], const uint8_t *message,
                       size_t message_len);
    void *ctx;
} boot_guard_port_t;

int boot_guard_prepare_update(const boot_guard_port_t *port, uint32_t app_addr,
                              uint32_t app_capacity);
int boot_guard_commit_update(const boot_guard_port_t *port, uint32_t app_addr,
                             uint32_t app_capacity, uint32_t image_size);
int boot_guard_abort_update(const boot_guard_port_t *port, uint32_t app_addr,
                            uint32_t app_capacity);
int boot_guard_boot(const boot_guard_port_t *port, uint32_t app_addr,
                    uint32_t app_capacity, uint32_t *payload_addr,
                    uint32_t *image_size);
int boot_guard_confirm_boot(const boot_guard_port_t *port);

const boot_guard_port_t *boot_guard_hw_port(void);
int boot_esam_verify_image(void *ctx, const uint8_t public_key[32],
                           const uint8_t signature[64], const uint8_t *message,
                           size_t message_len);

#endif /* BOOT_GUARD_H */
