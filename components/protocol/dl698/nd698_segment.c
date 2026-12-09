#include "components/protocol/dl698/nd698_segment.h"

#include <string.h>

void nd698_segment_rx_init(nd698_segment_rx_t *seg)
{
    memset(seg, 0, sizeof(*seg));
    nd_block_init(&seg->block);
    seg->phase = ND698_SEG_RX_NEED_FIELD;
}

static void seg_reset(nd698_segment_rx_t *seg)
{
    nd_block_init(&seg->block);
    seg->frame_count = 0;
    seg->apdu_len = 0;
    seg->opened = 0;
    /* The retransmission anchors belong to the transfer being reset; keeping
     * them let a new transfer's LAST segment truncate against stale lengths. */
    seg->last_segment = 0;
    seg->apdu_l_len = 0;
}

static int seg_append(nd698_segment_rx_t *seg, uint8_t *base,
                      uint16_t offset, uint16_t length)
{
    nd_frame_t *frame;

    if (seg->frame_count >= ND698_SEG_RX_FRAMES) {
        return -1;
    }
    if (offset != seg->block.total_len) {
        return -1;
    }
    frame = &seg->frames[seg->frame_count++];
    frame->data = base + offset;
    frame->len = length;
    frame->next = NULL;
    frame->owner = NULL;
    frame->release = NULL;
    if (nd_block_append(&seg->block, frame) != 0) {
        seg->frame_count--;
        return -1;
    }
    seg->apdu_len = (uint16_t)seg->block.total_len;
    return 0;
}

static void seg_truncate(nd698_segment_rx_t *seg, uint16_t length)
{
    nd_frame_t *frame;
    uint8_t count = 0;

    if (nd_block_truncate(&seg->block, length) != 0) {
        seg_reset(seg);
        return;
    }
    for (frame = seg->block.first; frame != NULL; frame = frame->next) {
        count++;
    }
    seg->frame_count = count;
    seg->apdu_len = (uint16_t)seg->block.total_len;
}

nd698_seg_result_t nd698_segment_rx_step(nd698_segment_rx_t *seg,
                                         uint8_t *base, uint16_t cap,
                                         const uint8_t *payload,
                                         uint16_t payload_len,
                                         uint8_t *confirm,
                                         uint16_t *confirm_len)
{
    const uint8_t *data = payload;
    uint16_t data_len;
    uint16_t offset = 0;
    uint16_t field;

    if (seg->phase == ND698_SEG_RX_NEED_FIELD) {
        if (payload_len < 2) {
            return ND698_SEG_DROP;
        }
        seg->field = (uint16_t)(payload[0] | ((uint16_t)payload[1] << 8));
        seg->phase = ND698_SEG_RX_HAVE_FIELD;
        data += 2;
        data_len = (uint16_t)(payload_len - 2);
    } else {
        data_len = payload_len;
    }

    /* Every segmented frame carries its own two-byte field. */
    seg->phase = ND698_SEG_RX_NEED_FIELD;
    field = seg->field;
    if (!((ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_FIRST)
          || (ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_LAST)
          || (ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_MIDDLE))) {
        return ND698_SEG_DROP;
    }

    if (ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_FIRST) {
        if (data_len > cap) {
            return ND698_SEG_DROP;
        }
        seg_reset(seg);
        seg->opened = 1u;
        seg->segment_no = 1;
        memcpy(base, data, data_len);
        if (seg_append(seg, base, 0, data_len) != 0) {
            seg_reset(seg);
            return ND698_SEG_DROP;
        }
    } else if ((seg->opened == 0u) || (ND698_SEGMENT_NO(field) == 0u)) {
        /* A MIDDLE/LAST outside an opened transfer, or the reserved segment
         * number zero: drop it without touching the open block. */
        return ND698_SEG_DROP;
    } else if ((ND698_SEGMENT_NO(field) == seg->segment_no)
               || (ND698_SEGMENT_NO(field) == seg->last_segment)) {
        if ((ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_MIDDLE)
            || (ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_LAST)) {
            if (ND698_SEGMENT_NO(field) == seg->last_segment) {
                seg->segment_no = seg->last_segment;
                seg_truncate(seg, seg->apdu_l_len);
            }
            if (ND698_SEGMENT_NO(field) == seg->segment_no) {
                seg->last_segment = seg->segment_no;
                seg->apdu_l_len = seg->apdu_len;
            }
            seg->segment_no++;
            if (ND698_SEGMENT_TYPE(field) == ND698_SEGMENT_LAST) {
                seg->segment_no = 0;
                seg->opened = 0u;
            }
            offset = seg->block.total_len;
            if ((uint32_t)offset + data_len > cap) {
                seg_reset(seg);
                return ND698_SEG_DROP;
            }
            memcpy(base + offset, data, data_len);
            if (seg_append(seg, base, offset, data_len) != 0) {
                seg_reset(seg);
                return ND698_SEG_DROP;
            }
        }
    } else {
        if (data_len > cap) {
            return ND698_SEG_DROP;
        }
        memcpy(base, data, data_len);
        seg_reset(seg);
        seg->segment_no = 0;
    }

    if (ND698_SEGMENT_TYPE(seg->field) == ND698_SEGMENT_LAST) {
        /* A LAST with no accumulated payload never opened a transfer (rogue
         * or out-of-order segment); completing it would hand an empty APDU
         * to the request dispatcher. */
        return (seg->block.total_len != 0u) ? ND698_SEG_COMPLETE
                                            : ND698_SEG_DROP;
    }

    field = (uint16_t)((seg->field & 0x3fffu) | 0x8000u);
    confirm[0] = (uint8_t)(field & 0x00ffu);
    confirm[1] = (uint8_t)(field >> 8);
    *confirm_len = 2;
    return ND698_SEG_CONFIRM;
}

uint16_t nd698_segment_tx_step(uint8_t *ctrl, uint16_t *segment_no,
                               nd698_tx_segment_t *phase,
                               uint16_t apdu_len, uint16_t max_len)
{
    if (apdu_len > max_len) {
        *ctrl |= 0x20u;
        if (*phase == ND698_TX_SINGLE) {
            *phase = ND698_TX_FIRST;
            *segment_no = 0;
        } else {
            *phase = ND698_TX_MIDDLE;
            *segment_no = (uint16_t)((*segment_no & 0x0fffu) | (3u << 14));
        }
        return max_len;
    }
    if (*phase != ND698_TX_SINGLE) {
        *ctrl |= 0x20u;
        *phase = ND698_TX_LAST;
        *segment_no = (uint16_t)((*segment_no & 0x0fffu) | (1u << 14));
    }
    return apdu_len;
}
