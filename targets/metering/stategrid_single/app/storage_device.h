#ifndef ND_TARGET_STATEGRID_STORAGE_DEVICE_H
#define ND_TARGET_STATEGRID_STORAGE_DEVICE_H

#include <stdint.h>

#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"

/* Resource-tool storage by RES_DEV_* name. The board owns the chips; this is
 * the only place a name maps to one. */
#ifdef __arm__
int nd_eeprom_storage_read_arm(uint32_t addr, uint8_t *buf, uint16_t len);
int nd_eeprom_storage_write_arm(uint32_t addr, const uint8_t *buf, uint16_t len);
int nd_storage_read_arm(uint8_t device_name, uint32_t addr, uint8_t *buf, uint16_t len);
int nd_storage_write_arm(uint8_t device_name, uint32_t addr, const uint8_t *buf, uint16_t len);
int nd_storage_erase_arm(uint8_t device_name, uint32_t addr);
uint32_t nd_storage_size_arm(uint8_t device_name);
#define nd_eeprom_storage_read(inst, addr, buf, len)       ((void)(inst), nd_eeprom_storage_read_arm((addr), (buf), (len)))
#define nd_eeprom_storage_write(inst, addr, buf, len)      ((void)(inst), nd_eeprom_storage_write_arm((addr), (buf), (len)))
#define nd_storage_read(inst, dev, addr, buf, len)         ((void)(inst), nd_storage_read_arm((dev), (addr), (buf), (len)))
#define nd_storage_write(inst, dev, addr, buf, len)        ((void)(inst), nd_storage_write_arm((dev), (addr), (buf), (len)))
#define nd_storage_erase(inst, dev, addr)                  ((void)(inst), nd_storage_erase_arm((dev), (addr)))
#define nd_storage_size(inst, dev)                         ((void)(inst), nd_storage_size_arm((dev)))
#else
int nd_eeprom_storage_read(stategrid_context_t *instance, uint32_t addr,
                           uint8_t *buf, uint16_t len);
int nd_eeprom_storage_write(stategrid_context_t *instance, uint32_t addr,
                            const uint8_t *buf, uint16_t len);
int nd_storage_read(stategrid_context_t *instance, uint8_t device_name,
                    uint32_t addr, uint8_t *buf, uint16_t len);
int nd_storage_write(stategrid_context_t *instance, uint8_t device_name,
                     uint32_t addr, const uint8_t *buf, uint16_t len);
int nd_storage_erase(stategrid_context_t *instance, uint8_t device_name,
                     uint32_t addr);
uint32_t nd_storage_size(stategrid_context_t *instance,
                         uint8_t device_name);
#endif

#endif
