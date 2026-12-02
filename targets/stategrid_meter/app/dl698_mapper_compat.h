#ifndef DL698_MAPPER_COMPAT_H
#define DL698_MAPPER_COMPAT_H

#include <stdint.h>

struct rsd_info_t;

/* Decoded record helpers shared by the 698 mappers after the wire layer
 * moved to the engine. */
uint32_t dt_buf_to_second(uint8_t *dt);
int second_to_dt_buf(uint32_t timesec, uint8_t *dt);
uint8_t select_record_time_check(uint8_t *src, uint8_t non_period,
                                 struct rsd_info_t *rsd_info);

#endif
