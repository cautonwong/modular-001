/* libFuzzer target: 645 receive scanner, request decoder and the 0x12
 * report-pull window.
 *
 * The scanner is driven from up to ND645_PREAMBLE_LEN leading 0xFE bytes so a
 * transmitted frame (preamble included) is accepted. The request decoder
 * writes through its const buffer and reads a length field, so it only runs on
 * a frame nd645_frame_parse accepted, and on a mutable copy. The follow
 * window is primed from the same bytes so mutations reach the pull bounds. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dl645/nd645_frame.h"
#include "components/protocol/dl645/nd645_report.h"
#include "components/protocol/dl645/nd645_request.h"
#include "components/protocol/dl645/nd645_types.h"

static void drive_report(const uint8_t *data, size_t size)
{
    nd645_follow_t follow;
    nd645_follow_reply_t reply;
    uint8_t window[64];

    nd645_report_reset(&follow);
    if (size < 5u || size > 0xFFFFu) {
        return;
    }
    /* A small window exercises the too-small and drained-window branches. */
    (void)nd645_report_window(&follow, window, (uint16_t)sizeof(window), data,
                              (uint16_t)(size - 4u),
                              (uint8_t)(data[0] & 1u));
    (void)nd645_report_pull(&follow, window, (uint16_t)sizeof(window), data,
                            (uint16_t)size, &reply);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    uint8_t wire[ND645_RX_MAX + ND645_PREAMBLE_LEN];
    uint8_t tsa[ND645_ADDR_LEN];

    if (size == 0u || size > 0xFFFFu) {
        return 0;
    }
    for (uint8_t index = 0; index < ND645_ADDR_LEN; index++) {
        tsa[index] = data[(size_t)index % size];
    }

    for (uint16_t skip = 0;
         skip < ND645_PREAMBLE_LEN && (size_t)skip < size; skip++) {
        nd645_frame_t frame;
        nd645_frame_result_t parsed = nd645_frame_parse(
            data + skip, (uint16_t)(size - skip), &frame);

        if (parsed != ND645_FRAME_OK || frame.frame_len > sizeof(wire)) {
            continue;
        }
        memcpy(wire, data + skip, frame.frame_len);

        nd645_request_t request;
        memset(&request, 0, sizeof(request));
        nd645_request_decode(&request, wire, frame.frame_len);
        (void)nd645_request_classify(request.addr, tsa);
        (void)nd645_request_route(&request, frame.addr, tsa);
    }
    drive_report(data, size);
    return 0;
}
