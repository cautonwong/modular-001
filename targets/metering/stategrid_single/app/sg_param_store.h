#ifndef ND_TARGET_STATEGRID_SG_PARAM_STORE_H
#define ND_TARGET_STATEGRID_SG_PARAM_STORE_H

#include <stdint.h>

#include "components/core/ports/resource_access.h"

/* EEPROM layout shared by the direct parameter store and the resource table.
 * STATIC_BP/PERSIST/EVENT depend on the mbase section sizes and stay in
 * resource_tool.c. */
#define SG_EE_OFF_PARAM1    0u
#define SG_EE_OFF_PARAM1_BP 1024u
#define SG_EE_OFF_PARAM     (SG_EE_OFF_PARAM1_BP + 1024u)
#define SG_EE_OFF_STATIC    (SG_EE_OFF_PARAM + 15u * 1024u)

/* Checksummed EEPROM parameter record window used by the log ring. */
int16_t sg_verify_data(void *ctx, uint32_t addr, uint16_t offset,
                       uint8_t *buf, uint16_t size, uint16_t len);
int16_t sg_update_verify(void *ctx, uint32_t addr, uint16_t offset,
                         uint8_t *buf, uint16_t size, uint16_t len);

#endif /* ND_TARGET_STATEGRID_SG_PARAM_STORE_H */
