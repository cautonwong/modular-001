/* libFuzzer target: boot patcher and bounded flash file handler. The fuzzer
 * input fills the patch image; the mock flash/EEPROM storage stays bounded and
 * the three files use fixed non-overlapping regions. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "infra/boot/Updata/file_handler.h"

static uint8_t eeprom[256];
static uint8_t flash[0x6000];

static uint8_t *file_offset(FLASH_ADDRESS address, int data_size)
{
    if (data_size < 0 || address > sizeof(flash)
        || (size_t)data_size > sizeof(flash) - address) {
        return NULL;
    }
    return flash + address;
}

int eeprom_read(FLASH_ADDRESS address, uint8_t *data, int data_size)
{
    if (data == NULL || data_size < 0 || address > sizeof(eeprom)
        || (size_t)data_size > sizeof(eeprom) - address) {
        return -1;
    }
    memcpy(data, eeprom + address, (size_t)data_size);
    return data_size;
}

int eeprom_write(FLASH_ADDRESS address, uint8_t *data, int data_size)
{
    if (data == NULL || data_size < 0 || address > sizeof(eeprom)
        || (size_t)data_size > sizeof(eeprom) - address) {
        return -1;
    }
    memcpy(eeprom + address, data, (size_t)data_size);
    return data_size;
}

int flash_read(FLASH_ADDRESS address, uint8_t *data, int data_size)
{
    uint8_t *source = file_offset(address, data_size);
    if (data == NULL || source == NULL) {
        return -1;
    }
    memcpy(data, source, (size_t)data_size);
    return data_size;
}

int flash_write(FLASH_ADDRESS address, uint8_t *data, int data_size)
{
    uint8_t *destination = file_offset(address, data_size);
    if (data == NULL || destination == NULL) {
        return -1;
    }
    memcpy(destination, data, (size_t)data_size);
    return data_size;
}

static void put_info(unsigned address, FLASH_ADDRESS file_address,
                     off_t len)
{
    FILE_INFORMATION info;
    info.file_address = file_address;
    info.len = len;
    info.file_status = FILE_CLOSE;
    (void)eeprom_write(address, (uint8_t *)&info, (int)sizeof(info));
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    FILE_ID *old_file;
    FILE_ID *patch_file;
    FILE_ID *new_file;
    size_t patch_len;
    size_t old_len;

    memset(eeprom, 0xFF, sizeof(eeprom));
    memset(flash, 0xFF, sizeof(flash));
    if (size < 16u || size > 0x1000u) {
        return 0;
    }
    old_len = 0x1000u;
    patch_len = size;
    memcpy(flash + 0x2000u, data, patch_len);
    for (size_t index = 0u; index < old_len; index++) {
        flash[index] = (uint8_t)(index ^ data[index % size]);
    }
    put_info(0x10u, 0x0000u, (off_t)old_len);
    put_info(0x20u, 0x2000u, (off_t)patch_len);
    put_info(0x30u, 0x4000u, 0);
    old_file = file_open(0x10u, FILEREAD_ONLY);
    patch_file = file_open(0x20u, FILEREAD_ONLY);
    new_file = file_open(0x30u, FILEWRITE_ONLY);
    if (old_file != NULL && patch_file != NULL && new_file != NULL) {
        (void)BsPatch(old_file, patch_file, new_file);
    }
    if (old_file != NULL) {
        (void)file_close(old_file);
    }
    if (patch_file != NULL) {
        (void)file_close(patch_file);
    }
    if (new_file != NULL) {
        (void)file_close(new_file);
    }
    return 0;
}
