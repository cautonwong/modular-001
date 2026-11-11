#ifndef ND_DOMAIN_EVENTS_RECORD_CAPTURE_H
#define ND_DOMAIN_EVENTS_RECORD_CAPTURE_H

#include <stdint.h>

typedef enum {
    ND_RECORD_CAPTURE_SET_TIME = 0,
    ND_RECORD_CAPTURE_PROGRAM,
    ND_RECORD_CAPTURE_DEFAULT
} nd_record_capture_kind_t;

uint32_t nd_record_capture_oad(nd_record_capture_kind_t kind, uint32_t oad,
                               uint8_t program_first_is_time_set);

#endif
