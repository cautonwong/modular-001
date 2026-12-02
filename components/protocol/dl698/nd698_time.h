#ifndef ND_DL698_TIME_H
#define ND_DL698_TIME_H

#include <stdint.h>

/* Time-tag field checks and conversions shared by the request parser and
 * the report encoder. Values are the legacy wire semantics. */

#define ND698_TIME_WILDCARD 1

uint8_t nd698_data_time_check(uint8_t *date_time, uint8_t type);
uint32_t nd698_time_tag_interval(uint8_t *date, uint8_t type);
uint32_t nd698_datetime_to_second(uint8_t *date, uint8_t type);

#endif
