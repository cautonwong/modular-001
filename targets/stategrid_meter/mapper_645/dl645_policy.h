#ifndef ND_TARGET_STATEGRID_MAPPER_645_POLICY_H
#define ND_TARGET_STATEGRID_MAPPER_645_POLICY_H

#include <stdint.h>

/* Target policy the 645 handlers ask for: infrared read permission and the
 * plaintext password comparison. Both read meter_base through the product
 * context; the protocol engine never sees them. */

uint8_t nd645_ir_chl_check(void *instance, uint32_t id, uint8_t chl);
uint8_t nd645_cmp_password(void *instance, const uint8_t entered[4]);

#endif
