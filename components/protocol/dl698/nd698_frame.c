#include "components/protocol/dl698/nd698_frame.h"
#include <stddef.h>
#include <string.h>
#include "components/protocol/dl698/nd698_wire.h"
/* The SA length nibble addresses up to 16 bytes; both frame endpoints must
 * hold that many before the address phase or the TX copy runs. */
_Static_assert((ND698_SA_LEN(0xFFu) + 1u)
                   <= sizeof(((nd698_rx_frame_t *)0)->addr),
               "rx address buffer holds the longest SA");
_Static_assert((ND698_SA_LEN(0xFFu) + 1u)
                   <= sizeof(((nd698_tx_frame_t *)0)->addr),
               "tx address buffer holds the longest SA");
uint16_t nd698_crc16(uint16_t crc, uint8_t byte)
{
    uint8_t i;
    crc = (uint16_t)(crc ^ byte);
    for (i = 0; i < 8u; i++) {
        uint16_t mask = (uint16_t)(-(int16_t)(crc & 1u));
        crc = (uint16_t)((crc >> 1) ^ (0x8408u & mask));
    }
    return crc;
}
uint16_t nd698_crc16_finish(uint16_t crc)
{
    return (uint16_t)(crc ^ 0xFFFFu);
}
__attribute__((noinline))
void nd698_frame_rx_reset(nd698_rx_frame_t *rx)
{
    rx->phase = ND698_RX_HEADER;
    rx->index = 0;
}
__attribute__((noinline))
static nd698_rx_event_t rx_reject(nd698_rx_frame_t *rx,
                                  nd698_rx_error_t error)
{
    rx->phase = ND698_RX_HEADER;
    rx->err = error;
    rx->err_count++;
    return ND698_RX_EV_REJECT;
}
nd698_rx_event_t nd698_frame_rx_step(nd698_rx_frame_t *rx, uint8_t byte)
{
    uint8_t phase = (uint8_t)rx->phase;
    if ((phase >= (uint8_t)ND698_RX_LEN_LO)
        && (phase <= (uint8_t)ND698_RX_PAYLOAD)) {
        rx->crc_f = nd698_crc16(rx->crc_f, byte);
        if (phase <= (uint8_t)ND698_RX_ADDR) {
            rx->crc_h = nd698_crc16(rx->crc_h, byte);
        }
    }
    switch (rx->phase) {
    case ND698_RX_HEADER:
        if (byte != 0x68) {
            return rx_reject(rx, ND698_RX_ERR_START);
        }
        rx->crc_h = 0xffff;
        rx->crc_f = 0xffff;
        rx->phase = ND698_RX_LEN_LO;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_LEN_LO:
        rx->frame_len = byte;
        rx->phase = ND698_RX_LEN_HI;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_LEN_HI:
        rx->frame_len = (uint16_t)((rx->frame_len
                                    | ((uint16_t)byte << 8)) & 0x3fffu);
        if (rx->frame_len < 11) {
            return rx_reject(rx, ND698_RX_ERR_LENGTH);
        }
        rx->phase = ND698_RX_CTRL;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_CTRL:
        if ((ND698_FC_CODE(byte) != 1) && (ND698_FC_CODE(byte) != 3)) {
            return rx_reject(rx, ND698_RX_ERR_CTRL);
        }
        rx->ctrl = byte;
        rx->phase = ND698_RX_SA;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_SA: {
        uint8_t logic = (uint8_t)ND698_SA_LOGIC_TYPE(byte);
        rx->sa = byte;
        rx->addr_len = ND698_SA_LEN(byte);
        rx->index = 0;
        /* L counts from the length field through the tail, so an empty
         * payload needs 11 + addr_len, plus the extended logic address
         * byte when the SA logic-type bit is set; a shorter L underflows
         * PAYLOAD. */
        if (rx->frame_len
            < (uint16_t)(11u + rx->addr_len + logic)) {
            return rx_reject(rx, ND698_RX_ERR_LENGTH);
        }
        rx->phase = logic ? ND698_RX_LA : ND698_RX_ADDR;
        return ND698_RX_EV_NEED_MORE;
    }
    case ND698_RX_LA:
        rx->la = byte;
        rx->index = 0;
        rx->phase = ND698_RX_ADDR;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_ADDR:
        if (rx->index == (uint16_t)rx->addr_len + 1) {
            rx->ca = byte;
            rx->phase = ND698_RX_HCS_LO;
        } else {
            rx->addr[rx->index++] = byte;
        }
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_HCS_LO:
    case ND698_RX_FCS_LO: {
        uint16_t crc;
        if (phase == (uint8_t)ND698_RX_HCS_LO) {
            rx->crc_h = nd698_crc16_finish(rx->crc_h);
            crc = rx->crc_h;
        } else {
            rx->crc_f = nd698_crc16_finish(rx->crc_f);
            crc = rx->crc_f;
        }
        if (byte != (uint8_t)(crc & 0xff)) {
            return rx_reject(rx, (phase == (uint8_t)ND698_RX_HCS_LO)
                                     ? ND698_RX_ERR_HCS_LO
                                     : ND698_RX_ERR_FCS_LO);
        }
        rx->phase = (nd698_rx_phase_t)(phase + 1u);
        return ND698_RX_EV_NEED_MORE;
    }
    case ND698_RX_HCS_HI:
    case ND698_RX_FCS_HI: {
        uint16_t crc = (phase == (uint8_t)ND698_RX_HCS_HI)
                           ? rx->crc_h : rx->crc_f;
        if (byte != (uint8_t)(crc >> 8)) {
            return rx_reject(rx, (phase == (uint8_t)ND698_RX_HCS_HI)
                                     ? ND698_RX_ERR_HCS_HI
                                     : ND698_RX_ERR_FCS_HI);
        }
        if (phase == (uint8_t)ND698_RX_HCS_HI) {
            rx->index = 0;
            rx->phase = ND698_RX_PAYLOAD;
            return ND698_RX_EV_HEADER_OK;
        }
        rx->phase = ND698_RX_TAIL;
        return ND698_RX_EV_NEED_MORE;
    }
    case ND698_RX_PAYLOAD:
        if (rx->frame_len > 2048) {
            return rx_reject(rx, ND698_RX_ERR_SIZE);
        }
        /* The extended logic address byte also counts in L, so the last
         * payload byte sits one byte earlier on those frames. */
        if (rx->index
            == (uint16_t)(rx->frame_len - 11u - rx->addr_len
                          - (ND698_SA_LOGIC_TYPE(rx->sa) ? 1u : 0u))) {
            rx->phase = ND698_RX_FCS_LO;
            return ND698_RX_EV_NEED_MORE;
        }
        rx->index++;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_TAIL:
        if (byte != 0x16) {
            rx->phase = ND698_RX_HEADER;
            rx->err = ND698_RX_ERR_TAIL;
            return ND698_RX_EV_REJECT;
        }
        return ND698_RX_EV_FRAME_OK;
    }
    rx->err = ND698_RX_ERR_PHASE;
    return ND698_RX_EV_REJECT;
}
__attribute__((noinline))
int nd698_frame_tx_begin(nd698_tx_frame_t *tx, nd_mut_span_t out,
                         const uint8_t *addr, uint8_t addr_len,
                         uint8_t sa, uint8_t ca, uint8_t ctrl,
                         uint16_t apdu_len)
{
    uint8_t *o;
    uint16_t len;
    uint16_t at;
    uint16_t crc;
    uint16_t header_crc;
    uint8_t i;
    if ((tx == NULL) || (out.ptr == NULL) || (addr == NULL)
        || (addr_len == 0) || (addr_len > sizeof(tx->addr))) {
        return -1;
    }
    if ((uint32_t)out.len + 12u + addr_len > out.cap) {
        return -1;
    }
    tx->out = out;
    tx->length = 0;
    tx->crc_h = 0xffff;
    tx->crc_f = 0xffff;
    tx->sa = sa;
    tx->ca = ca;
    tx->addr_len = addr_len;
    memcpy(tx->addr, addr, addr_len);
    tx->ctrl = (uint8_t)(ctrl | 0x80); /* DIR=0: from the server */
    tx->segment = ND698_TX_SINGLE;
    tx->segment_no = 0;

    len = (uint16_t)(apdu_len + (uint16_t)(addr_len - 1) + 10);
    o = out.ptr + out.len;
    o[0] = 0xfe;
    o[1] = 0xfe;
    o[2] = 0xfe;
    o[3] = 0xfe;
    o[4] = 0x68;
    o[5] = (uint8_t)len;
    o[6] = (uint8_t)(len >> 8);
    o[7] = tx->ctrl;
    o[8] = sa;
    memcpy(o + 9, addr, addr_len);
    at = (uint16_t)(9u + addr_len);
    o[at++] = ca;
    crc = 0xffff;
    for (i = 5; i < (uint8_t)at; i++) {
        crc = nd698_crc16(crc, o[i]);
    }
    header_crc = nd698_crc16_finish(crc);
    o[at++] = (uint8_t)(header_crc & 0xff);
    o[at++] = (uint8_t)(header_crc >> 8);
    tx->crc_f = nd698_crc16(nd698_crc16(crc, o[at - 2u]), o[at - 1u]);
    tx->length = (uint16_t)(out.len + at);
    return 0;
}

__attribute__((noinline))
int nd698_frame_tx_apdu(nd698_tx_frame_t *tx, nd_span_t apdu)
{
    uint8_t *o;
    uint8_t crc_byte;
    uint8_t add;
    uint16_t i;
    uint16_t crc;

    if ((tx == NULL) || (apdu.ptr == NULL)) {
        return -1;
    }
    if ((uint32_t)tx->length + apdu.len > tx->out.cap) {
        return -1;
    }
    o = tx->out.ptr + tx->length;
    crc = tx->crc_f;
    add = (uint8_t)(ND698_IS_SCRAMBLER(tx->ctrl) ? 0x33u : 0u);
    for (i = 0; i < apdu.len; i++) {
        crc_byte = (uint8_t)(apdu.ptr[i] + add);
        crc = nd698_crc16(crc, crc_byte);
        o[i] = crc_byte;
    }
    tx->crc_f = crc;
    tx->length = (uint16_t)(tx->length + apdu.len);
    return 0;
}

__attribute__((noinline))
int nd698_frame_tx_finish(nd698_tx_frame_t *tx)
{
    uint8_t *o;

    if (tx == NULL) {
        return -1;
    }
    tx->crc_f = nd698_crc16_finish(tx->crc_f);
    if ((uint32_t)tx->length + 3u > tx->out.cap) {
        return -1;
    }
    o = tx->out.ptr + tx->length;
    o[0] = (uint8_t)(tx->crc_f & 0xff);
    o[1] = (uint8_t)(tx->crc_f >> 8);
    o[2] = 0x16;
    tx->length = (uint16_t)(tx->length + 3u);
    return 0;
}

