#include "Includes.H"
#include "boot_guard.h"

#define BOOT_FLASH_SECTOR_SIZE 512u

static int boot_eeprom_read(void *ctx, uint32_t addr, uint8_t *data,
                            uint32_t len)
{
    (void)ctx;
    if (data == NULL || len == 0u)
    {
        return 0;
    }
    return HD_Storage_Access(addr, data, len, STORAGE_READ) ? 0 : -1;
}

static int boot_eeprom_write(void *ctx, uint32_t addr, const uint8_t *data,
                             uint32_t len)
{
    (void)ctx;
    if (data == NULL || len == 0u)
    {
        return 0;
    }
    return HD_Storage_Access(addr, (uint8_t *)data, len, STORAGE_WRITE)
               ? 0
               : -1;
}

static int boot_flash_read(void *ctx, uint32_t addr, uint8_t *data,
                           uint32_t len)
{
    (void)ctx;
    if (data == NULL || len == 0u)
    {
        return 0;
    }
    return DF_Storage_Access(addr, data, len, (uint8_t)STORAGE_READ) ? 0 : -1;
}

static int boot_flash_write(void *ctx, uint32_t addr, const uint8_t *data,
                            uint32_t len)
{
    (void)ctx;
    if (data == NULL || len == 0u)
    {
        return 0;
    }
    return DF_Storage_Access(addr, (uint8_t *)data, len, 0x30u) ? 0 : -1;
}

static int boot_app_range_ok(uint32_t addr, uint32_t len)
{
    return (addr >= BOOT_APP_START_ADDR) && (addr <= BOOT_APP_FLASH_END)
           && (len <= BOOT_APP_FLASH_END - addr);
}

static const uint8_t *boot_app_map(void *ctx, uint32_t addr, uint32_t len)
{
    (void)ctx;
    if (!boot_app_range_ok(addr, len))
    {
        return NULL;
    }
    return (const uint8_t *)(uintptr_t)addr;
}

static int boot_app_erase(void *ctx, uint32_t addr, uint32_t len)
{
    uint32_t end;
    uint32_t sector;

    (void)ctx;
    if (len == 0u || !boot_app_range_ok(addr, len))
    {
        return -1;
    }
    end = addr + len;
    sector = addr & ~(BOOT_FLASH_SECTOR_SIZE - 1u);
    while (sector < end)
    {
        g_stSystemApi.Flash_EraseSector(sector);
        g_stSystemApi.WDT_Clear();
        sector += BOOT_FLASH_SECTOR_SIZE;
    }
    return 0;
}

static int boot_app_program(void *ctx, uint32_t addr, const uint8_t *data,
                            uint32_t len)
{
    (void)ctx;
    if (data == NULL || len == 0u || !boot_app_range_ok(addr, len))
    {
        return -1;
    }
    g_stSystemApi.Flash_ProgramByte(addr, (uint8_t *)data, len);
    g_stSystemApi.WDT_Clear();
    return 0;
}

#ifndef BOOT_ESAM_VERIFY_EXTERNAL
int boot_esam_verify_image(void *ctx, const uint8_t public_key[32],
                           const uint8_t signature[64], const uint8_t *message,
                           size_t message_len)
{
    (void)ctx;
    (void)public_key;
    (void)signature;
    (void)message;
    (void)message_len;
    return 0;
}
#endif

static const boot_guard_port_t boot_hw_port = {
    boot_eeprom_read,
    boot_eeprom_write,
    boot_flash_read,
    boot_flash_write,
    boot_app_map,
    boot_app_erase,
    boot_app_program,
    boot_esam_verify_image,
    NULL,
};

const boot_guard_port_t *boot_guard_hw_port(void)
{
    return &boot_hw_port;
}
