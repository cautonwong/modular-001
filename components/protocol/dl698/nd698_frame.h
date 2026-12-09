#ifndef ND_DL698_FRAME_H
#define ND_DL698_FRAME_H

#include <stdint.h>

#include "components/protocol/dl698/nd698_types.h"

/* 698 frame layer: one byte-step receiver and one frame builder. The
 * receiver exposes phases and error codes as enums; the builder writes the
 * whole frame into a caller-owned span. */

typedef enum {
    ND698_RX_HEADER = 0,
    ND698_RX_LEN_LO,
    ND698_RX_LEN_HI,
    ND698_RX_CTRL,
    ND698_RX_SA,
    ND698_RX_LA,
    ND698_RX_ADDR,
    ND698_RX_HCS_LO,
    ND698_RX_HCS_HI,
    ND698_RX_PAYLOAD,
    ND698_RX_FCS_LO,
    ND698_RX_FCS_HI,
    ND698_RX_TAIL
} nd698_rx_phase_t;

/* Wire error numbering is part of the compatibility contract
 * (`rx_err_codes`); values match the legacy err_type. */
typedef enum {
    ND698_RX_ERR_NONE = 0,
    ND698_RX_ERR_START = 1,
    ND698_RX_ERR_LENGTH = 2,
    ND698_RX_ERR_CTRL = 3,
    ND698_RX_ERR_HCS_LO = 4,
    ND698_RX_ERR_HCS_HI = 5,
    ND698_RX_ERR_SIZE = 6,
    ND698_RX_ERR_FCS_LO = 7,
    ND698_RX_ERR_FCS_HI = 8,
    ND698_RX_ERR_TAIL = 9,
    ND698_RX_ERR_PHASE = 10
} nd698_rx_error_t;

typedef struct {
    nd698_rx_phase_t phase;
    nd698_rx_error_t err;
    uint16_t frame_len;
    uint8_t ctrl;
    uint8_t sa;
    uint8_t ca;
    uint8_t la;
    uint8_t addr[16];      /* SA length nibble max 15 -> 16 address bytes */
    uint8_t addr_len;
    uint16_t index;
    uint16_t crc_h;
    uint16_t crc_f;
    uint16_t err_count;
} nd698_rx_frame_t;

typedef enum {
    ND698_RX_EV_NEED_MORE = 0,
    ND698_RX_EV_HEADER_OK,
    ND698_RX_EV_FRAME_OK,
    ND698_RX_EV_REJECT
} nd698_rx_event_t;

void nd698_frame_rx_reset(nd698_rx_frame_t *rx);
nd698_rx_event_t nd698_frame_rx_step(nd698_rx_frame_t *rx, uint8_t byte);

/* CRC-16/X-25: reflected 0x8408, init 0xffff, final xor 0xffff. */
uint16_t nd698_crc16(uint16_t crc, uint8_t byte);
uint16_t nd698_crc16_finish(uint16_t crc);

typedef enum {
    ND698_TX_SINGLE = 0,
    ND698_TX_FIRST,
    ND698_TX_MIDDLE,
    ND698_TX_LAST
} nd698_tx_segment_t;

typedef struct {
    nd_mut_span_t out;
    uint16_t length;
    uint16_t crc_h;
    uint16_t crc_f;
    uint8_t ctrl;
    uint8_t sa;
    uint8_t ca;
    uint8_t addr[16];
    uint8_t addr_len;      /* SA_LEN + 1 bytes passed to the header */
    nd698_tx_segment_t segment;
    uint16_t segment_no;
} nd698_tx_frame_t;

int nd698_frame_tx_begin(nd698_tx_frame_t *tx, nd_mut_span_t out,
                         const uint8_t *addr, uint8_t addr_len,
                         uint8_t sa, uint8_t ca, uint8_t ctrl,
                         uint16_t apdu_len);
int nd698_frame_tx_apdu(nd698_tx_frame_t *tx, nd_span_t apdu);
int nd698_frame_tx_finish(nd698_tx_frame_t *tx);

#endif
