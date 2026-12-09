#include "components/protocol/dl645/nd645_frame.h"

#include <string.h>

static uint8_t frame_cs(const uint8_t *buf, uint16_t end)
{
    uint8_t cs = 0;
    uint16_t i;

    for (i = 0; i < end; i++) {
        cs = (uint8_t)(cs + buf[i]);
    }
    return cs;
}

nd645_frame_result_t nd645_frame_parse(const uint8_t *buf, uint16_t len,
                                       nd645_frame_t *frame)
{
    uint16_t data_len;
    uint16_t total;
    uint16_t data_offset;
    uint8_t ctrl;

    if (len == 0u) {
        return ND645_FRAME_NEED_MORE;
    }
    if (buf[0] != ND645_START) {
        return ND645_FRAME_REJECT;
    }
    if (len < 8u) {
        return ND645_FRAME_NEED_MORE;
    }
    if (buf[7] != ND645_START) {
        return ND645_FRAME_REJECT;
    }
    if (len < 10u) {
        return ND645_FRAME_NEED_MORE;
    }
    ctrl = buf[8];
    if (ctrl == ND645_LONG_CTRL) {
        if (len < 11u) {
            return ND645_FRAME_NEED_MORE;
        }
        data_len = (uint16_t)((uint16_t)buf[9] | ((uint16_t)buf[10] << 8));
        if (data_len > ND645_LONG_MAX) {
            return ND645_FRAME_REJECT;
        }
        total = (uint16_t)(ND645_LONG_OVERHEAD + data_len);
        data_offset = 11u;
    } else {
        data_len = buf[9];
        if (data_len > data_max_len) {
            return ND645_FRAME_REJECT;
        }
        total = (uint16_t)(ND645_OVERHEAD + data_len);
        data_offset = 10u;
    }
    if (len < total) {
        return ND645_FRAME_NEED_MORE;
    }
    if (frame_cs(buf, (uint16_t)(total - 2u)) != buf[total - 2u]) {
        return ND645_FRAME_REJECT;
    }
    if (buf[total - 1u] != ND645_END) {
        return ND645_FRAME_REJECT;
    }
    frame->ctrl = ctrl;
    memcpy(frame->addr, buf + 1, ND645_ADDR_LEN);
    frame->data = (uint8_t *)(buf + data_offset);
    frame->data_len = data_len;
    frame->frame_len = total;
    return ND645_FRAME_OK;
}

static void tx_byte(uint8_t *buf, uint16_t *pos, uint8_t *cs, uint8_t value)
{
    buf[(*pos)++] = value;
    *cs = (uint8_t)(*cs + value);
}

int nd645_frame_tx(nd_mut_span_t out, const uint8_t tsa[ND645_ADDR_LEN],
                   uint8_t ctrl, const uint8_t *data, uint16_t data_len,
                   uint8_t segment_no)
{
    uint16_t total;
    uint16_t pos = 0;
    uint16_t i;
    uint8_t cs = 0;
    uint8_t append = segment_no != 0u ? 1u : 0u;

    /* The wire length is one byte; a longer payload silently truncated it
     * and the wrapped total slipped past the capacity check. */
    if ((uint32_t)data_len + (uint32_t)append > 0xFFu) {
        return -1;
    }
    total = (uint16_t)(ND645_PREAMBLE_LEN + 1u + ND645_ADDR_LEN + 1u + 1u
                       + 1u + data_len + append + 2u);
    if ((out.ptr == NULL) || (total > out.cap)) {
        return -1;
    }
    for (i = 0; i < ND645_PREAMBLE_LEN; i++) {
        out.ptr[pos++] = ND645_PREAMBLE;
    }
    tx_byte(out.ptr, &pos, &cs, ND645_START);
    for (i = 0; i < ND645_ADDR_LEN; i++) {
        tx_byte(out.ptr, &pos, &cs, tsa[i]);
    }
    tx_byte(out.ptr, &pos, &cs, ND645_START);
    tx_byte(out.ptr, &pos, &cs, ctrl);
    tx_byte(out.ptr, &pos, &cs, (uint8_t)(data_len + append));
    for (i = 0; i < data_len; i++) {
        tx_byte(out.ptr, &pos, &cs, (uint8_t)(data[i] + ND645_OFFSET));
    }
    if (append != 0u) {
        tx_byte(out.ptr, &pos, &cs, (uint8_t)(segment_no + ND645_OFFSET));
    }
    out.ptr[pos++] = cs;
    out.ptr[pos++] = ND645_END;
    out.len = pos;
    return (int)pos;
}
