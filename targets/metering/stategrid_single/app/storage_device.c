#include "targets/metering/stategrid_single/app/storage_device.h"

#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "targets/metering/stategrid_single/board/board_flash.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

#ifdef __arm__
int nd_eeprom_storage_read_arm(uint32_t addr, uint8_t *buf, uint16_t len)
{
    return nd_eeprom_read(board_eeprom(stategrid_board_root()), addr, buf, len);
}

int nd_storage_read_arm(uint8_t device_name, uint32_t addr, uint8_t *buf,
                        uint16_t len)
{
    if (device_name == RES_DEV_EEPROM) {
        return nd_eeprom_storage_read_arm(addr, buf, len);
    }
    if (device_name == RES_DEV_FLASH) {
        return nd_mx25l3206e_read(board_flash(stategrid_board_root()), addr, buf, len);
    }
    return -1;
}

static __attribute__((noinline)) int nd_storage_write_flash(
    uint32_t addr, const uint8_t *buf, uint16_t len)
{
    return nd_mx25l3206e_write(board_flash(stategrid_board_root()), addr, buf, len);
}

int nd_eeprom_storage_write_arm(uint32_t addr, const uint8_t *buf, uint16_t len)
{
    return nd_eeprom_write(board_eeprom(stategrid_board_root()), addr, buf, len);
}

int nd_storage_write_arm(uint8_t device_name, uint32_t addr, const uint8_t *buf,
                         uint16_t len)
{
    if (device_name == RES_DEV_EEPROM) {
        return nd_eeprom_storage_write_arm(addr, buf, len);
    }
    if (device_name == RES_DEV_FLASH) {
        return nd_storage_write_flash(addr, buf, len);
    }
    return -1;
}

int nd_storage_erase_arm(uint8_t device_name, uint32_t addr)
{
    if (device_name == RES_DEV_FLASH) {
        return nd_mx25l3206e_erase(board_flash(stategrid_board_root()), addr,
                                   ND_MX25L3206E_SECTOR_SIZE);
    }
    return 0;
}

uint32_t nd_storage_size_arm(uint8_t device_name)
{
    if (device_name == RES_DEV_EEPROM) return BOARD_EEPROM_SIZE;
    if (device_name == RES_DEV_FLASH) return BOARD_FLASH_SIZE;
    return 0;
}
#else
int nd_eeprom_storage_read(stategrid_context_t *instance, uint32_t addr,
                           uint8_t *buf, uint16_t len)
{
    if (instance == NULL || instance->board == NULL) {
        return -1;
    }
    return nd_eeprom_read(board_eeprom(instance->board), addr, buf, len);
}

int nd_storage_read(stategrid_context_t *instance, uint8_t device_name,
                    uint32_t addr, uint8_t *buf, uint16_t len)
{
    if (device_name == RES_DEV_EEPROM) {
        return nd_eeprom_storage_read(instance, addr, buf, len);
    }
    if (instance == NULL || instance->board == NULL) {
        return -1;
    }
    if (device_name == RES_DEV_FLASH) {
        return nd_mx25l3206e_read(board_flash(instance->board), addr, buf, len);
    }
    return -1;
}

static __attribute__((noinline)) int nd_storage_write_flash(
    stategrid_context_t *instance, uint32_t addr, const uint8_t *buf, uint16_t len)
{
    return nd_mx25l3206e_write(board_flash(instance->board), addr, buf, len);
}

int nd_eeprom_storage_write(stategrid_context_t *instance, uint32_t addr,
                            const uint8_t *buf, uint16_t len)
{
    if (instance == NULL || instance->board == NULL) {
        return -1;
    }
    return nd_eeprom_write(board_eeprom(instance->board), addr, buf, len);
}

int nd_storage_write(stategrid_context_t *instance, uint8_t device_name,
                     uint32_t addr, const uint8_t *buf, uint16_t len)
{
    if (device_name == RES_DEV_EEPROM) {
        return nd_eeprom_storage_write(instance, addr, buf, len);
    }
    if (instance == NULL || instance->board == NULL) {
        return -1;
    }
    if (device_name == RES_DEV_FLASH) {
        return nd_storage_write_flash(instance, addr, buf, len);
    }
    return -1;
}

int nd_storage_erase(stategrid_context_t *instance, uint8_t device_name,
                     uint32_t addr)
{
    if (instance == NULL || instance->board == NULL) {
        return -1;
    }
    if (device_name == RES_DEV_FLASH) {
        return nd_mx25l3206e_erase(board_flash(instance->board), addr,
                                   ND_MX25L3206E_SECTOR_SIZE);
    }
    return 0;
}

uint32_t nd_storage_size(stategrid_context_t *instance,
                         uint8_t device_name)
{
    if (instance == NULL || instance->board == NULL) {
        return 0;
    }
    if (device_name == RES_DEV_EEPROM) {
        return BOARD_EEPROM_SIZE;
    }
    if (device_name == RES_DEV_FLASH) {
        return BOARD_FLASH_SIZE;
    }
    return 0;
}
#endif
