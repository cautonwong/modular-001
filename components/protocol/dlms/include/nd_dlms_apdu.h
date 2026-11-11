#ifndef ND_DLMS_APDU_H
#define ND_DLMS_APDU_H

#include <stddef.h>
#include <stdint.h>

#include "components/protocol/dlms/include/nd_dlms_assoc.h"

int nd_dlms_apdu_encode_aarq(const nd_dlms_aarq_t *aarq, uint8_t *buffer,
                             size_t capacity, size_t *length);
int nd_dlms_apdu_decode_aarq(const uint8_t *buffer, size_t length,
                             nd_dlms_aarq_t *aarq);

#endif
