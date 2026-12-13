#include "components/protocol/dl698/nd698_frame.h"

#include <stddef.h>

#include "components/protocol/dl698/nd698_wire.h"

/* The SA length nibble addresses up to 16 bytes; both frame endpoints must
 * hold that many before the address phase or the TX copy runs. */
_Static_assert((ND698_SA_LEN(0xFFu) + 1u)
                   <= sizeof(((nd698_rx_frame_t *)0)->addr),
               "rx address buffer holds the longest SA");
_Static_assert((ND698_SA_LEN(0xFFu) + 1u)
                   <= sizeof(((nd698_tx_frame_t *)0)->addr),
               "tx address buffer holds the longest SA");

static const uint16_t k_crc16_nibble[16] = {0x0000u, 0x1081u, 0x2102u, 0x3183u, 0x4204u, 0x5285u, 0x6306u, 0x7387u,
                                             0x8408u, 0x9489u, 0xA50Au, 0xB58Bu, 0xC60Cu, 0xD68Du, 0xE70Eu, 0xF78Fu};
uint16_t nd698_crc16(uint16_t crc, uint8_t byte)
{
    crc = (uint16_t)(crc ^ byte);
    crc = (uint16_t)((crc >> 4) ^ k_crc16_nibble[crc & 0x0Fu]);
    crc = (uint16_t)((crc >> 4) ^ k_crc16_nibble[crc & 0x0Fu]);
    return crc;
}

uint16_t nd698_crc16_finish(uint16_t crc)
{
    return (uint16_t)(crc ^ 0xFFFFu);
}

void nd698_frame_rx_reset(nd698_rx_frame_t *rx)
{
    rx->phase = ND698_RX_HEADER;
    rx->index = 0;
}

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

    /* Header bytes feed both CRC registers; FCS_LO/FCS_HI/TAIL compare. */
    if ((phase >= (uint8_t)ND698_RX_LEN_LO)
        && (phase <= (uint8_t)ND698_RX_ADDR)) {
        rx->crc_h = nd698_crc16(rx->crc_h, byte);
    }
    if (((phase >= (uint8_t)ND698_RX_LEN_LO)
         && (phase <= (uint8_t)ND698_RX_ADDR))
        || (phase == (uint8_t)ND698_RX_HCS_LO)
        || (phase == (uint8_t)ND698_RX_HCS_HI)
        || (phase == (uint8_t)ND698_RX_PAYLOAD)) {
        rx->crc_f = nd698_crc16(rx->crc_f, byte);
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
        rx->frame_len = (uint16_t)(rx->frame_len | (uint16_t)(byte << 8));
        rx->frame_len &= 0x3fff;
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
    case ND698_RX_SA:
        rx->sa = byte;
        rx->addr_len = ND698_SA_LEN(byte);
        rx->index = 0;
        /* L counts from the length field through the tail, so an empty
         * payload needs 11 + addr_len, plus the extended logic address
         * byte when the SA logic-type bit is set; a shorter L underflows
         * PAYLOAD. */
        if (rx->frame_len
            < (uint16_t)(11u + rx->addr_len
                         + (ND698_SA_LOGIC_TYPE(byte) ? 1u : 0u))) {
            return rx_reject(rx, ND698_RX_ERR_LENGTH);
        }
        rx->phase = ND698_SA_LOGIC_TYPE(byte) ? ND698_RX_LA : ND698_RX_ADDR;
        return ND698_RX_EV_NEED_MORE;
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
        rx->crc_h = nd698_crc16_finish(rx->crc_h);
        if (byte != (rx->crc_h & 0xff)) {
            return rx_reject(rx, ND698_RX_ERR_HCS_LO);
        }
        rx->phase = ND698_RX_HCS_HI;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_HCS_HI:
        if (byte != ((rx->crc_h >> 8) & 0xff)) {
            return rx_reject(rx, ND698_RX_ERR_HCS_HI);
        }
        rx->index = 0;
        rx->phase = ND698_RX_PAYLOAD;
        return ND698_RX_EV_HEADER_OK;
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
    case ND698_RX_FCS_LO:
        rx->crc_f = nd698_crc16_finish(rx->crc_f);
        if (byte != (rx->crc_f & 0xff)) {
            return rx_reject(rx, ND698_RX_ERR_FCS_LO);
        }
        rx->phase = ND698_RX_FCS_HI;
        return ND698_RX_EV_NEED_MORE;
    case ND698_RX_FCS_HI:
        if (byte != ((rx->crc_f >> 8) & 0xff)) {
            return rx_reject(rx, ND698_RX_ERR_FCS_HI);
        }
        rx->phase = ND698_RX_TAIL;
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

static void tx_wire(nd698_tx_frame_t *tx, nd_wire_w_t *w, uint8_t byte)
{
    tx->crc_f = nd698_crc16(tx->crc_f, byte);
    nd_w_u8(w, byte);
}

int nd698_frame_tx_begin(nd698_tx_frame_t *tx, nd_mut_span_t out,
                         const uint8_t *addr, uint8_t addr_len,
                         uint8_t sa, uint8_t ca, uint8_t ctrl,
                         uint16_t apdu_len)
{
    nd_wire_w_t w;
    uint16_t len;
    uint16_t header_crc;
    uint8_t i;

    if ((tx == NULL) || (out.ptr == NULL) || (addr == NULL)
        || (addr_len == 0) || (addr_len > sizeof(tx->addr))) {
        return -1;
    }
    tx->out = out;
    tx->length = 0;
    tx->crc_h = 0xffff;
    tx->crc_f = 0xffff;
    tx->sa = sa;
    tx->ca = ca;
    tx->addr_len = addr_len;
    for (i = 0; i < addr_len; i++) {
        tx->addr[i] = addr[i];
    }
    tx->ctrl = (uint8_t)(ctrl | 0x80); /* DIR=0: from the server */
    tx->segment = ND698_TX_SINGLE;
    tx->segment_no = 0;

    len = (uint16_t)(apdu_len + (uint16_t)(addr_len - 1) + 10);

    /* Header CRC covers L, C, SA, address and CA; FCS starts at L. */
    header_crc = 0xffff;
    header_crc = nd698_crc16(header_crc, (uint8_t)(len & 0xff));
    header_crc = nd698_crc16(header_crc, (uint8_t)(len >> 8));
    header_crc = nd698_crc16(header_crc, tx->ctrl);
    header_crc = nd698_crc16(header_crc, sa);
    for (i = 0; i < addr_len; i++) {
        header_crc = nd698_crc16(header_crc, tx->addr[i]);
    }
    header_crc = nd698_crc16(header_crc, ca);
    header_crc = nd698_crc16_finish(header_crc);

    nd_w_init(&w, out);
    for (i = 0; i < 4u; i++) {
        nd_w_u8(&w, 0xfe);
    }
    nd_w_u8(&w, 0x68);
    tx_wire(tx, &w, (uint8_t)(len & 0xff));
    tx_wire(tx, &w, (uint8_t)(len >> 8));
    tx_wire(tx, &w, tx->ctrl);
    tx_wire(tx, &w, sa);
    for (i = 0; i < addr_len; i++) {
        tx_wire(tx, &w, tx->addr[i]);
    }
    tx_wire(tx, &w, ca);
    nd_w_u8(&w, (uint8_t)(header_crc & 0xff));
    tx->crc_f = nd698_crc16(tx->crc_f, (uint8_t)(header_crc & 0xff));
    nd_w_u8(&w, (uint8_t)(header_crc >> 8));
    tx->crc_f = nd698_crc16(tx->crc_f, (uint8_t)(header_crc >> 8));
    if (w.err != 0u) {
        return -1;
    }
    tx->length = w.len;
    return 0;
}

int nd698_frame_tx_apdu(nd698_tx_frame_t *tx, nd_span_t apdu)
{
    nd_wire_w_t w;
    uint8_t byte;
    uint16_t i;

    if ((tx == NULL) || (apdu.ptr == NULL)) {
        return -1;
    }
    nd_w_init(&w, (nd_mut_span_t){ tx->out.ptr, tx->out.cap, tx->length });
    for (i = 0; i < apdu.len; i++) {
        byte = apdu.ptr[i];
        if (ND698_IS_SCRAMBLER(tx->ctrl)) {
            byte = (uint8_t)(byte + 0x33);
        }
        tx->crc_f = nd698_crc16(tx->crc_f, byte);
        nd_w_u8(&w, byte);
    }
    if (w.err != 0u) {
        return -1;
    }
    tx->length = w.len;
    return 0;
}

int nd698_frame_tx_finish(nd698_tx_frame_t *tx)
{
    nd_wire_w_t w;

    if (tx == NULL) {
        return -1;
    }
    tx->crc_f = nd698_crc16_finish(tx->crc_f);
    nd_w_init(&w, (nd_mut_span_t){ tx->out.ptr, tx->out.cap, tx->length });
    nd_w_u8(&w, (uint8_t)(tx->crc_f & 0xff));
    nd_w_u8(&w, (uint8_t)(tx->crc_f >> 8));
    nd_w_u8(&w, 0x16);
    if (w.err != 0u) {
        return -1;
    }
    tx->length = w.len;
    return 0;
}

