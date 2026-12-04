#include <stddef.h>
#include <string.h>
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"

uint8_t axdr_decode(uint8_t type, const uint8_t *buf, uint16_t remaining,
                    uint16_t *len)
{
    (void)type;
    if (buf == NULL || remaining < 1u
        || (buf[0] == 0x81 && remaining < 2u)
        || (buf[0] == 0x82 && remaining < 3u))
    {
        if (len != NULL) *len = 0;
        return 0;
    }
    if (buf[0] < 128)
    {
        if (len != NULL) *len = buf[0];
        return 1;
    }
    else if (buf[0] == 0x81)
    {
        if (len != NULL) *len = buf[1];
        return 2;
    }
    else if (buf[0] == 0x82)
    {
        if (len != NULL) *len = ((uint16_t)buf[1] << 8) + buf[2];
        return 3;
    }
    else
    {
        if (len != NULL) *len = 0;
        return 0;
    }
}

uint8_t axdr_len_encode(uint8_t* buf, uint16_t len)
{
    if (len < 128)
    {
        if (buf != NULL)
        {
            buf[0] = (uint8_t)len;
        }

        return 1;
    }
    else if (len < 256)
    {
        if (buf != NULL)
        {
            buf[0] = 0x81;
            buf[1] = (uint8_t)len;
        }

        return 2;
    }
    else
    {
        if (buf != NULL)
        {
            buf[0] = 0x82;
            buf[1] = (uint8_t)(len >> 8);
            buf[2] = (uint8_t)len;
        }

        return 3;
    }
}

/* Decode the A-XDR length form at buf, bounded by remaining. Returns the
 * number of form bytes, or 0 for an invalid or truncated form. */
static uint8_t axdr_len_form_decode(const uint8_t *buf, uint16_t remaining,
                                    uint16_t *len)
{
    if (remaining < 1)
    {
        return 0;
    }
    if (buf[0] < 128)
    {
        *len = buf[0];
        return 1;
    }
    if (buf[0] == 0x81)
    {
        if (remaining < 2)
        {
            return 0;
        }
        *len = buf[1];
        return 2;
    }
    if (buf[0] == 0x82)
    {
        if (remaining < 3)
        {
            return 0;
        }
        *len = ((uint16_t)buf[1] << 8) + buf[2];
        return 3;
    }
    *len = 0;
    return 0;
}

/* Total byte length of one A-XDR value (tag included), or 0 when the value
 * does not fit in remaining bytes. Never reads past data + remaining.
 *
 * The container walk is iterative: a bounded frame stack replaces the
 * former self-recursion, so the Cortex-M0 call-graph stack bound is finite
 * and malformed nesting cannot recurse without limit. The legacy per-tag
 * bounds checks are preserved. */
#define AXDR_LEN_MAX_DEPTH 12u

typedef struct
{
    uint16_t start;
    uint16_t next;
    uint8_t left;
    uint8_t adjust;
} axdr_len_frame_t;

uint16_t axdr_get_len(const uint8_t *data, uint16_t remaining)
{
    axdr_len_frame_t stack[AXDR_LEN_MAX_DEPTH];
    uint16_t off = 0;
    uint16_t len = 0;
    uint16_t total_len = 0;
    uint16_t data_len = 0;
    uint16_t form_len = 0;
    uint8_t depth = 0;
    uint8_t type = 0;
    uint8_t num = 0;
    uint8_t subtype = 0;

    if (data == NULL || remaining == 0) { return 0; }

    for (;;)
    {
        uint16_t avail = (uint16_t)(remaining - off);
        uint16_t child_start = 0;
        uint8_t child_count = 0;
        uint8_t child_adjust = 0;
        uint8_t push = 0;

        if (avail == 0) { return 0; }
        type = data[off];

        switch (type)
        {
        case ND698_TYPE_NULL:
            len = 1;
            break;

        case ND698_TYPE_ARRAY:
        case ND698_TYPE_STRUCTURE:
            if (avail < 2) { return 0; }
            num = data[off + 1];
            if (num == 0)
            {
                len = 2;
            }
            else
            {
                push = 1;
                child_start = (uint16_t)(off + 2);
                child_count = num;
            }
            break;

        case ND698_TYPE_BOOL:
        case ND698_TYPE_ENUM:
        case ND698_TYPE_INTEGER:
        case ND698_TYPE_UNSIGNED:
            len = avail >= 2 ? 2 : 0;
            break;

        case ND698_TYPE_LONG:
        case ND698_TYPE_LONG_UNSIGNED:
        case ND698_TYPE_SCALER_UNIT:
        case ND698_TYPE_OI:
            len = avail >= 3 ? 3 : 0;
            break;

        case ND698_TYPE_DOUBLE_LONG:
        case ND698_TYPE_DOUBLE_LONG_UNSIGNED:
        case ND698_TYPE_OAD:
        case ND698_TYPE_OMD:
            len = avail >= 5 ? 5 : 0;
            break;

        case ND698_TYPE_LONG64:
        case ND698_TYPE_LONG64_UNSIGNED:
            len = avail >= 9 ? 9 : 0;
            break;

        case ND698_TYPE_BIT_STRING:
        case ND698_TYPE_OCTET_STRING:
        case ND698_TYPE_VISIBLE_STRING:
        case ND698_TYPE_UTF8_STRING:
        case ND698_TYPE_TSA:
        case ND698_TYPE_MAC:
        case ND698_TYPE_RN:
            form_len = axdr_len_form_decode(data + off + 1,
                                            (uint16_t)(avail - 1), &data_len);
            if (form_len == 0) { return 0; }
            total_len = (uint16_t)(1 + form_len);
            if (ND698_TYPE_BIT_STRING == type)
            {
                data_len = (uint16_t)((data_len + 7) / 8);
            }
            if (data_len > avail - total_len) { return 0; }
            len = (uint16_t)(total_len + data_len);
            break;

        case ND698_TYPE_DATE_TIME:
            len = avail >= 11 ? 11 : 0;
            break;

        case ND698_TYPE_DATE:
        case ND698_TYPE_COMDCB:
            len = avail >= 6 ? 6 : 0;
            break;

        case ND698_TYPE_TIME:
        case ND698_TYPE_TI:
            len = avail >= 4 ? 4 : 0;
            break;

        case ND698_TYPE_DATE_TIME_S:
            len = avail >= 8 ? 8 : 0;
            break;

        case ND698_TYPE_REGION:
            if (avail < 2) { return 0; }
            push = 1;
            child_start = (uint16_t)(off + 1);
            child_count = 2;
            break;

        case ND698_TYPE_RSD:
            if (avail < 2) { return 0; }
            subtype = data[off + 1];
            if (subtype == 0)
            {
                len = 1;
            }
            else if (subtype == 9)
            {
                len = 2;
            }
            else if ((subtype == 1) || (subtype == 2))
            {
                if (avail < 7) { return 0; }
                push = 1;
                child_start = (uint16_t)(off + 6);
                child_count = (subtype == 1) ? 1 : 3;
                /* The legacy RSD count omits the one-byte subtype; keep
                 * the record-length oracle byte-identical. */
                child_adjust = 1;
            }
            else
            {
                return 0;
            }
            break;

        case ND698_TYPE_CSD:
            if (avail < 6) { return 0; }
            len = 6;
            if (1 == data[off + 1])
            {
                if (avail < 7) { return 0; }
                total_len = (uint16_t)(7 + data[off + 6] * 4);
                if (total_len > avail) { return 0; }
                len = total_len;
            }
            break;

        case ND698_TYPE_SID:
            if (avail < 6) { return 0; }
            form_len = axdr_len_form_decode(data + off + 5,
                                            (uint16_t)(avail - 5), &data_len);
            if (form_len == 0) { return 0; }
            total_len = (uint16_t)(5 + form_len);
            if (data_len > avail - total_len) { return 0; }
            len = (uint16_t)(total_len + data_len);
            break;

        case ND698_TYPE_SID_MAC:
            if (avail < 6) { return 0; }
            form_len = axdr_len_form_decode(data + off + 5,
                                            (uint16_t)(avail - 5), &data_len);
            if (form_len == 0) { return 0; }
            total_len = (uint16_t)(5 + form_len);
            if (data_len > avail - total_len) { return 0; }
            total_len = (uint16_t)(total_len + data_len);
            if (total_len >= avail) { return 0; }
            form_len = axdr_len_form_decode(data + off + total_len,
                                            (uint16_t)(avail - total_len),
                                            &data_len);
            if (form_len == 0 || data_len > avail - total_len - form_len) { return 0; }
            len = (uint16_t)(total_len + form_len + data_len);
            break;

        case ND698_TYPE_ROAD:
            if (avail < 5) { return 0; }
            num = data[off + 4];
            if ((uint16_t)(5 + num * 4) > avail) { return 0; }
            len = (uint16_t)(4 + num * 4);
            break;

        case ND698_TYPE_RCSD:
            len = 1;
            if (avail < 2) { return 0; }
            num = data[off + 1];
            while (num-- > 0)
            {
                if (avail < (uint16_t)(len + 2)) { return 0; }
                subtype = data[off + 1 + len];
                len = (uint16_t)(len + 5);
                if (1 == subtype)
                {
                    if (avail < (uint16_t)(len + 2)) { return 0; }
                    subtype = data[off + 1 + len];
                    len = (uint16_t)(len + subtype * 4);
                }
                if (len > avail) { return 0; }
            }
            break;

        default:
            return 0;
        }

        if (push)
        {
            if (depth >= AXDR_LEN_MAX_DEPTH) { return 0; }
            stack[depth].start = off;
            stack[depth].next = child_start;
            stack[depth].left = child_count;
            stack[depth].adjust = child_adjust;
            depth++;
            off = child_start;
            continue;
        }
        if (len == 0) { return 0; }

        for (;;)
        {
            uint16_t end;
            axdr_len_frame_t *frame;

            if (len > (uint16_t)(remaining - off)) { return 0; }
            if (depth == 0)
            {
                return len;
            }
            end = (uint16_t)(off + len);
            frame = &stack[depth - 1];
            if (frame->next != off) { return 0; }
            frame->next = end;
            frame->left--;
            if (frame->left != 0)
            {
                off = end;
                break;
            }
            len = (uint16_t)(end - frame->start - frame->adjust);
            off = frame->start;
            depth--;
        }
    }
}

uint32_t nd_dl698_ti_to_second(uint8_t unit, uint16_t interval)
{
    switch (unit)
    {
    case 0: /* second */
        return interval;
    case 1: /* minute */
        return (uint32_t)interval * 60u;
    case 2: /* hour */
        return (uint32_t)interval * 3600u;
    case 3: /* day */
        return (uint32_t)interval * 86400u;
    case 4: /* month, 30 days */
        return (uint32_t)interval * 2592000u;
    case 5: /* year, 365 days */
        return (uint32_t)interval * 31536000u;
    default:
        return 0;
    }
}

