#include "components/protocol/dl698/nd698_request.h"

#include <stddef.h>

#include "components/protocol/dl698/nd698_axdr.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_time.h"

enum {
    ND698_GET_NORMAL = 1,
    ND698_GET_NORMAL_LIST = 2,
    ND698_GET_RECORD = 3,
    ND698_GET_RECORD_LIST = 4,
    ND698_GET_NEXT = 5
};

enum {
    ND698_SET_NORMAL = 1,
    ND698_SET_NORMAL_LIST = 2,
    ND698_SET_THEN_GET = 3
};

/* Walk the OAD list after the PIID and return the request body length. GET
 * record choices carry RSD+RCSD per OAD; SET/ACTION choices carry one A-XDR
 * value per OAD and choice 3 adds the getOAD plus one delay byte. */
static int request_body_len(const uint8_t *p, uint16_t remaining,
                            uint8_t choice, uint8_t set, uint16_t *out_len)
{
    uint16_t pos = 0;
    uint16_t count = 1;
    uint16_t form;
    uint16_t value_len;
    uint16_t rsd_len;
    uint16_t rcsd_len;
    uint8_t list = 1;
    uint8_t i;

    if (set != 0u) {
        if (choice > ND698_SET_THEN_GET) {
            return -1;
        }
    } else {
        if (choice > ND698_GET_NEXT) {
            return -1;
        }
        if (choice == ND698_GET_NEXT) {
            if (remaining < 2u) {
                return -1;
            }
            *out_len = 2;
            return 0;
        }
    }
    if (((set == 0u)
         && ((choice == ND698_GET_NORMAL_LIST)
             || (choice == ND698_GET_RECORD_LIST)))
        || ((set != 0u)
            && ((choice == ND698_SET_NORMAL_LIST)
                || (choice == ND698_SET_THEN_GET)))) {
        if (remaining < 1u) {
            return -1;
        }
        form = axdr_decode(ND698_TYPE_OCTET_STRING, p, remaining, &count);
        if (form == 0u) {
            return -1;
        }
        /* An empty list has no item; 128 or more items would make the
         * response count byte 0x80..0xFF, which is a long-form A-XDR length
         * marker, not a count. The legacy cast also let a 256 count
         * truncate to zero and accept a body with no OADs. */
        if ((count == 0u) || (count > 127u)) {
            return -1;
        }
        pos = form;
        list = (uint8_t)count;
    }
    for (i = 0; i < list; i++) {
        if ((uint32_t)pos + 4u > remaining) {
            return -1;
        }
        pos = (uint16_t)(pos + 4);
        if ((set == 0u)
            && ((choice == ND698_GET_RECORD)
                || (choice == ND698_GET_RECORD_LIST))) {
            rsd_len = 0;
            rcsd_len = 0;
            value_len = nd698_axdr_record_len_get(
                p + pos, (uint16_t)(remaining - pos), &rsd_len, &rcsd_len);
            if ((value_len == 0u) || (rsd_len == 0u) || (rcsd_len == 0u)) {
                return -1;
            }
            pos = (uint16_t)(pos + value_len);
        } else if (set != 0u) {
            value_len = axdr_get_len(p + pos, (uint16_t)(remaining - pos));
            if (value_len == 0u) {
                return -1;
            }
            pos = (uint16_t)(pos + value_len);
            if (choice == ND698_SET_THEN_GET) {
                if ((uint32_t)pos + 5u > remaining) {
                    return -1;
                }
                pos = (uint16_t)(pos + 5);
            }
        }
    }
    *out_len = pos;
    return 0;
}

/* Decode the leading count form of a list choice. */
static int list_count(const uint8_t *p, uint16_t len, uint16_t pos,
                      uint16_t *count)
{
    uint16_t form;

    if ((uint32_t)pos + 1u > len) {
        return -1;
    }
    form = axdr_decode(ND698_TYPE_OCTET_STRING, p + pos,
                       (uint16_t)(len - pos), count);
    return (form == 0u) ? -1 : 0;
}

static int parse_time_tag(nd_span_t apdu, uint16_t at, uint32_t now_seconds,
                          nd698_request_t *req)
{
    uint8_t tag;
    uint8_t length;

    if (at >= apdu.len) {
        return -1;
    }
    tag = apdu.ptr[at];
    length = (tag == 1u) ? 11u : 1u;
    if ((uint32_t)at + length > apdu.len) {
        return -1;
    }
    req->time_tag.ptr = apdu.ptr + at;
    req->time_tag.len = length;
    req->header.time_tag_valid = (tag == 1u)
        ? nd698_time_tag_check(apdu.ptr + at, now_seconds) : 0;
    return (int)length;
}

int nd698_request_parse(nd_span_t apdu, uint16_t offset, uint32_t now_seconds,
                        nd698_request_t *req)
{
    uint16_t body_start;
    uint16_t body_len = 0;
    uint16_t pos;
    uint16_t count = 0;
    int tag_len;
    uint8_t set;

    if ((apdu.ptr == NULL) || (offset >= apdu.len)) {
        return -1;
    }
    if ((req->service != ND698_SVC_CONNECT_REQUEST)
        && (req->service != ND698_SVC_RELEASE_REQUEST)) {
        req->choice = apdu.ptr[offset++];
    }
    if (offset >= apdu.len) {
        return -1;
    }
    req->piid = apdu.ptr[offset++];
    body_start = offset;
    pos = offset;
    req->oad_count = 0;
    req->oads = (nd_span_t){ apdu.ptr + body_start, 0 };

    switch (req->service) {
    case ND698_SVC_GET_REQUEST:
    case ND698_SVC_SET_REQUEST:
    case ND698_SVC_ACTION_REQUEST:
        set = (uint8_t)((req->service == ND698_SVC_GET_REQUEST) ? 0 : 1);
        if (request_body_len(apdu.ptr + pos, (uint16_t)(apdu.len - pos),
                             req->choice, set, &body_len) != 0) {
            return -1;
        }
        if (set == 0u) {
            req->oad_count = (uint8_t)((req->choice == ND698_GET_NORMAL)
                                       || (req->choice == ND698_GET_RECORD));
            if ((req->choice == ND698_GET_NORMAL_LIST)
                || (req->choice == ND698_GET_RECORD_LIST)) {
                if (list_count(apdu.ptr, apdu.len, pos, &count) != 0) {
                    return -1;
                }
                req->oad_count = count;
            }
        } else {
            req->oad_count = (req->choice == ND698_SET_NORMAL) ? 1u : 0u;
            if ((req->choice == ND698_SET_NORMAL_LIST)
                || (req->choice == ND698_SET_THEN_GET)) {
                if (list_count(apdu.ptr, apdu.len, pos, &count) != 0) {
                    return -1;
                }
                req->oad_count = count;
            }
            req->oads = (nd_span_t){ apdu.ptr + body_start, body_len };
        }
        pos = (uint16_t)(pos + body_len);
        break;
    case ND698_SVC_CONNECT_REQUEST:
        /* The session owns the 38-byte body and its mechanism bytes. */
        return 0;
    case ND698_SVC_RELEASE_REQUEST:
        tag_len = parse_time_tag(apdu, pos, now_seconds, req);
        if (tag_len < 0) {
            return -1;
        }
        return ((uint32_t)pos + (uint32_t)tag_len == apdu.len) ? 0 : -1;
    default: /* REPORT-Response: choice 1/2, count octet then OADs. */
        if (req->service == ND698_SVC_REPORT_RESPONSE && (pos >= apdu.len
            || req->choice < 1u || req->choice > 2u)) return -1;
        req->oads = (nd_span_t){ apdu.ptr + pos, (uint16_t)(apdu.len - pos) };
        return 0;
    }

    if (req->oads.len == 0) {
        req->oads = (nd_span_t){ apdu.ptr + body_start, body_len };
    }
    tag_len = parse_time_tag(apdu, pos, now_seconds, req);
    if (tag_len < 0) {
        return -1;
    }
    return ((uint32_t)pos + (uint32_t)tag_len == apdu.len) ? 0 : -1;
}
