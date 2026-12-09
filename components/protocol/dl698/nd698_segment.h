#ifndef ND_DL698_SEGMENT_H
#define ND_DL698_SEGMENT_H

#include <stdint.h>

#include "components/core/buf/nd_buf.h"
#include "components/protocol/dl698/nd698_frame.h"

/* 698 segmentation. RX reassembles the APDU from typed segments and asks
 * the caller to return a two-byte confirmation, or reports a complete APDU.
 * TX picks the wire segment type and packs the segment field. */

typedef enum {
    ND698_SEG_RX_NEED_FIELD = 0,
    ND698_SEG_RX_HAVE_FIELD
} nd698_seg_rx_phase_t;

#define ND698_SEG_RX_FRAMES 6u

typedef struct {
    nd698_seg_rx_phase_t phase;
    uint16_t field;          /* received segment field */
    uint16_t segment_no;
    uint16_t last_segment;
    uint16_t apdu_l_len;
    uint16_t apdu_len;       /* assembled bytes */
    uint8_t frame_count;
    uint8_t opened;          /* a FIRST opened this transfer */
    nd_block_t block;
    nd_frame_t frames[ND698_SEG_RX_FRAMES];
} nd698_segment_rx_t;

typedef enum {
    ND698_SEG_COMPLETE = 1,  /* the APDU is complete; no reply */
    ND698_SEG_CONFIRM = 0,   /* a confirmation frame is ready in `confirm` */
    ND698_SEG_DROP = -1      /* malformed or out of order; drop silently */
} nd698_seg_result_t;

void nd698_segment_rx_init(nd698_segment_rx_t *seg);

/* Consume one frame payload (starting with the two-byte segment field).
 * Assembled frames live in base[0..cap). On CONFIRM, confirm[0..1] hold the
 * masked segment field and *confirm_len is 2. */
nd698_seg_result_t nd698_segment_rx_step(nd698_segment_rx_t *seg,
                                         uint8_t *base, uint16_t cap,
                                         const uint8_t *payload,
                                         uint16_t payload_len,
                                         uint8_t *confirm,
                                         uint16_t *confirm_len);

/* Pick the TX segment type. Mutates ctrl (segment bit) and *segment_no
 * (packed type + number); returns the APDU bytes to send in this frame. */
uint16_t nd698_segment_tx_step(uint8_t *ctrl, uint16_t *segment_no,
                               nd698_tx_segment_t *phase,
                               uint16_t apdu_len, uint16_t max_len);

#endif
