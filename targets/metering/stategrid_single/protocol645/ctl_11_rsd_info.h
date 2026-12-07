#ifndef CTL_11_RSD_INFO_H
#define CTL_11_RSD_INFO_H

#include <stdint.h>

/* Decoded 698 record-selection descriptor used by the 645 record mapper. */
struct rsd_info_t {
    uint8_t select;
    uint8_t mode;
    uint8_t last_no;
    uint32_t start_mark;
    uint32_t end_mark;
    uint32_t interval;
    uint32_t interval_special;
};

#endif
