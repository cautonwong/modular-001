#ifndef ND_DL645_FRAME_H
#define ND_DL645_FRAME_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl645/nd645_types.h"

/* 645 frame layer: the receive scanner and the wire packer. */

typedef enum {
    ND645_FRAME_NEED_MORE = 0,
    ND645_FRAME_OK,
    ND645_FRAME_REJECT
} nd645_frame_result_t;

typedef struct {
    uint8_t ctrl;
    uint8_t addr[ND645_ADDR_LEN];
    uint8_t *data;          /* frame data, still scrambled */
    uint16_t data_len;
    uint16_t frame_len;     /* bytes from the leading 0x68 through 0x16 */
} nd645_frame_t;

/* Parse a frame starting at buf[0]. REJECT means the first byte cannot begin
 * a frame; the scanner drops it and retries from the next byte. */
nd645_frame_result_t nd645_frame_parse(const uint8_t *buf, uint16_t len,
                                       nd645_frame_t *frame);

/* Build a complete wire frame (preamble included). segment_no != 0 appends
 * it as the last data byte and counts it in the length field. Returns the
 * frame length, or -1 when out is too small. */
int nd645_frame_tx(nd_mut_span_t out, const uint8_t tsa[ND645_ADDR_LEN],
                   uint8_t ctrl, const uint8_t *data, uint16_t data_len,
                   uint8_t segment_no);

#endif
