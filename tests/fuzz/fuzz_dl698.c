/* libFuzzer target: 698 request/record parsers and the A-XDR helpers.
 *
 * The input is one APDU as the engine receives it after the frame layer:
 * data[0] is the service octet, so nd698_request_parse is called with
 * offset 1 and the service read from the wire. The record decoder is driven
 * the way nd698_record.c drives it: only after nd698_axdr_record_len_get has
 * bounded the record. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dl698/nd698_axdr.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/protocol/dl698/nd698_request.h"
#include "components/protocol/dl698/nd698_segment.h"
#include "components/protocol/dl698/nd698_time.h"
#include "components/protocol/dl698/nd698_types.h"

/* The nibble-table CRC must stay bit-identical to the bitwise reference. */
static uint16_t crc16_reference(uint16_t crc, uint8_t byte)
{
    crc = (uint16_t)(crc ^ byte);
    for (uint8_t bit = 0; bit < 8; bit++) {
        crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0x8408u)
                         : (uint16_t)(crc >> 1);
    }
    return crc;
}

static void check_crc16(const uint8_t *data, size_t size)
{
    static const uint16_t initial[] = {0xFFFFu, 0x0000u, 0x1234u};

    for (size_t index = 0; index < size; index++) {
        for (size_t state = 0; state < sizeof(initial) / sizeof(initial[0]);
             state++) {
            uint16_t expected = crc16_reference(initial[state], data[index]);
            uint16_t actual = nd698_crc16(initial[state], data[index]);
            if (actual != expected) {
                __builtin_trap();
            }
        }
    }
}

/* The RX segment state machine consumes one payload per step; a FIRST opens a
 * transfer, MIDDLE/LAST continue it. Replaying the payload three times covers
 * the rogue LAST and retransmission branches the engine can reach. */
static void drive_segment(const uint8_t *data, uint16_t len)
{
    nd698_segment_rx_t seg;
    uint8_t base[256];
    uint8_t confirm[2];
    uint16_t confirm_len;
    unsigned step;

    nd698_segment_rx_init(&seg);
    for (step = 0u; step < 3u; step++) {
        confirm_len = 0;
        (void)nd698_segment_rx_step(&seg, base, (uint16_t)sizeof(base), data,
                                    len, confirm, &confirm_len);
    }
}

static void parse_request(const uint8_t *data, uint16_t len, uint8_t service,
                          uint32_t now)
{
    nd698_request_t request;

    if (len < 2u) {
        return;
    }
    memset(&request, 0, sizeof(request));
    request.service = service;
    (void)nd698_request_parse((nd_span_t){ data, len }, 1u, now, &request);
}

static void decode_record(const uint8_t *data, uint16_t len)
{
    static const uint32_t oads[] = {
        0x301e0200u, /* event, event selector */
        0x50010200u, /* freeze, periodic */
        0x50020200u, /* freeze, fixed */
        0x50060200u  /* freeze, month */
    };
    uint16_t rsd_len;
    uint16_t rcsd_len;
    uint16_t total;

    rsd_len = 0;
    rcsd_len = 0;
    total = nd698_axdr_record_len_get(data, len, &rsd_len, &rcsd_len);
    if (total == 0u || total > len) {
        return;
    }
    for (size_t index = 0; index < sizeof(oads) / sizeof(oads[0]); index++) {
        nd698_axdr_cursor_t cursor = { data, total, 0 };
        nd698_rsd_info_t rsd;

        if (nd698_rsd_decode(&cursor, oads[index], &rsd) < 0) {
            continue;
        }
        uint32_t rcsd[ND698_REQ_RCSD_MAX + 1u];
        (void)nd698_rcsd_decode(&cursor, oads[index], rcsd);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const uint8_t services[] = {
        ND698_SVC_GET_REQUEST,
        ND698_SVC_SET_REQUEST,
        ND698_SVC_ACTION_REQUEST,
        ND698_SVC_CONNECT_REQUEST,
        ND698_SVC_RELEASE_REQUEST,
        ND698_SVC_REPORT_RESPONSE
    };
    uint16_t len;
    uint32_t now;
    uint8_t encoded[4];
    uint16_t form;
    uint16_t payload;

    if (size == 0u || size > 0xFFFFu) {
        return 0;
    }
    len = (uint16_t)size;
    now = (uint32_t)data[len - 1u] * 4096u;
    check_crc16(data, size);

    /* The wire's own service first, then every service branch. */
    parse_request(data, len, data[0], now);
    for (size_t index = 0; index < sizeof(services) / sizeof(services[0]);
         index++) {
        parse_request(data, len, services[index], now);
    }

    /* A-XDR helpers on the same bytes. axdr_decode needs its whole form. */
    (void)axdr_get_len(data, len);
    form = 0;
    payload = 0;
    if (len >= 3u) {
        form = axdr_decode(data[0], data, (uint16_t)len, &payload);
    }
    (void)form;
    (void)payload;
    (void)axdr_len_encode(encoded, (uint16_t)(((uint16_t)data[0] << 8)
                                              | data[len - 1u]));
    (void)nd_dl698_ti_to_second((uint8_t)(data[0] % 6u),
                                (uint16_t)((uint16_t)data[len - 1u] << 8));

    if (len >= 3u) {
        nd698_axdr_cursor_t cursor = { data, len, 0 };
        uint16_t offset;
        uint16_t len_len;

        (void)nd698_axdr_get_octet_string(&cursor, &offset, &len_len);
    }

    if (len >= 7u) {
        (void)nd698_data_time_check(data, (uint8_t)(data[0] & 1u));
        (void)nd698_datetime_to_second(data, 0u);
    }
    if (len >= 3u) {
        (void)nd698_time_tag_interval(data, (uint8_t)(data[0] & 1u));
    }
    if (len >= 11u) {
        (void)nd698_time_tag_check(data, now);
    }

    decode_record(data, len);
    drive_segment(data, len);
    return 0;
}
