#ifndef ND_PROFILE_STORE_H
#define ND_PROFILE_STORE_H

#include <stddef.h>
#include <stdint.h>

#include "domain/common/calendar.h"
#include "domain/common/store.h"

typedef struct nd_profile_store nd_profile_store_t;

nd_profile_store_t *nd_profile_store_create(nd_store_t *store,
                                            uint32_t base_offset,
                                            uint16_t capacity);
int nd_profile_store_append(nd_profile_store_t *profile,
                            const nd_datetime_t *time, uint8_t status,
                            const uint8_t *record, size_t length);
int nd_profile_store_read(const nd_profile_store_t *profile, uint32_t index,
                          uint8_t *record, size_t capacity, size_t *length);
int nd_profile_store_reset(nd_profile_store_t *profile);

#endif
