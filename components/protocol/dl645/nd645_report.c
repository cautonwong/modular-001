#include "components/protocol/dl645/nd645_report.h"

#include <string.h>

void nd645_report_reset(nd645_follow_t *follow)
{
    follow->active = 0;
    follow->report = 0;
    follow->segment_no = 0;
    follow->rd = 0;
    follow->wr = 0;
    follow->follow_max = MAX_READ_DATAFILED_LEN;
}

int nd645_report_window(nd645_follow_t *follow, uint8_t *window,
                        uint16_t cap, const uint8_t *src, uint16_t len,
                        uint8_t report)
{
    if ((uint32_t)len + 4u > cap) {
        nd645_report_reset(follow);
        return -1;
    }
    memmove(window + 4, src, len);
    follow->active = 1;
    follow->report = report;
    follow->segment_no = 0;
    follow->rd = 4;
    follow->wr = (uint16_t)(4u + len);
    return 0;
}

int nd645_report_pull(nd645_follow_t *follow, uint8_t *window,
                      uint16_t cap, const uint8_t *data, uint16_t data_len,
                      nd645_follow_reply_t *reply)
{
    static const uint8_t report_id[4] = { 0x01, 0x15, 0x00, 0x04 };
    uint16_t pending;
    uint16_t chunk;
    uint8_t capped;
    uint8_t seq;

    reply->ctrl = 0;
    reply->data = (nd_span_t){ NULL, 0 };
    reply->append_segment = 0;
    reply->segment_no = 0;
    (void)data_len;
    if ((follow == NULL) || (window == NULL)) {
        return 0;
    }
    if (follow->active == 0u) {
        return 0;
    }
    if ((follow->rd < 4u) || (follow->rd > follow->wr)
        || (follow->wr > cap)) {
        nd645_report_reset(follow);
        return 0;
    }
    /* The reply carries a 4-byte id plus the segment byte; a shorter payload
     * can not be matched against the window and must not read past it. */
    if (data_len < 5u) {
        nd645_report_reset(follow);
        return 0;
    }
    seq = data[4];
    if (seq != (uint8_t)(follow->segment_no + 1u)) {
        if (follow->rd >= cap) {
            nd645_report_reset(follow);
            return 0;
        }
        /* Legacy answer: one byte of the pending window, error control. */
        reply->data = (nd_span_t){ window + follow->rd, 1 };
        reply->ctrl = (uint8_t)(0x12u | 0xC0u);
        nd645_report_reset(follow);
        return 1;
    }
    pending = (uint16_t)(follow->wr - follow->rd);
    capped = pending > follow->follow_max ? 1u : 0u;
    chunk = capped != 0u ? follow->follow_max : pending;
    if (follow->report != 0u) {
        memcpy(window + follow->rd - 4u, report_id, sizeof(report_id));
    } else {
        memcpy(window + follow->rd - 4u, data, 4);
    }
    follow->segment_no++;
    reply->data = (nd_span_t){ window + follow->rd - 4u,
                               (uint16_t)(4u + chunk) };
    reply->ctrl = (uint8_t)(0x12u | 0x80u);
    if (capped != 0u) {
        reply->ctrl = (uint8_t)(reply->ctrl | FOLLOW_FRAM_FLAG);
    }
    reply->append_segment = 1;
    reply->segment_no = follow->segment_no;
    follow->rd = (uint16_t)(follow->rd + chunk);
    if (capped == 0u) {
        /* The final window segment ends the follow; otherwise the next pull
         * would answer the drained window forever. */
        follow->active = 0;
    }
    return 1;
}
