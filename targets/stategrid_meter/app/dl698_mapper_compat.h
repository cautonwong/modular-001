#ifndef DL698_MAPPER_COMPAT_H
#define DL698_MAPPER_COMPAT_H

#include <stdint.h>

struct rsd_info_t;

/* Decoded record helpers shared by the 698 mappers after the wire layer
 * moved to the engine. */
uint8_t select_record_time_check(uint8_t *src, uint8_t non_period,
                                 struct rsd_info_t *rsd_info);

#endif
