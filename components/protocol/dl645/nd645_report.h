#ifndef ND_DL645_REPORT_H
#define ND_DL645_REPORT_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl645/nd645_types.h"

/* 645 follow-up frames: the pending segment window and the 0x12 pull
 * protocol. The window lives in caller storage and reserves four prefix
 * bytes for the identifier each reply repeats. */

typedef struct {
    uint8_t active;          /* pending data exists */
    uint8_t report;          /* pending data is the report-state block */
    uint8_t segment_no;
    uint16_t rd;
    uint16_t wr;
    uint8_t follow_max;
} nd645_follow_t;

typedef struct {
    uint8_t ctrl;            /* 0 = no response */
    nd_span_t data;
    uint8_t append_segment;
    uint8_t segment_no;
} nd645_follow_reply_t;

void nd645_report_reset(nd645_follow_t *follow);

/* Copy src[0..len) behind the prefix and make it the pending window.
 * Returns 0, or -1 when the window buffer is too small. */
int nd645_report_window(nd645_follow_t *follow, uint8_t *window,
                        uint16_t cap, const uint8_t *src, uint16_t len,
                        uint8_t report);

/* Handle a 0x12 request. Returns 1 with a reply (its data points into
 * window), 0 with no answer. */
int nd645_report_pull(nd645_follow_t *follow, uint8_t *window,
                      uint16_t cap, const uint8_t *data, uint16_t data_len,
                      nd645_follow_reply_t *reply);

#endif
