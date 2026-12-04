#ifndef ND_TARGET_STATEGRID_SECURITY_MODE_MAP_H
#define ND_TARGET_STATEGRID_SECURITY_MODE_MAP_H

#include <stdint.h>

#include "domains/common/security/security_request.h"

uint16_t nd_security_mode_lookup(uint16_t oi);
int nd_security_plain_read_allowed(uint32_t oad);
int nd_security_infrared_oad_allowed(uint32_t oad);
int nd_security_broadcast_time_rule(uint32_t oad,
                                    const nd_security_request_t *request);

#endif
