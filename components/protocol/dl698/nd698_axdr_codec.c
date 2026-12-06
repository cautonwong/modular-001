#include <stddef.h>

#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"

/* Fixed wire size per scalar tag, tag byte included; 0 means not fixed. */
static uint8_t fixed_size(uint8_t tag)
{
    switch (tag) {
    case ND698_TYPE_NULL: return 1;
    case ND698_TYPE_BOOL: case ND698_TYPE_INTEGER:
    case ND698_TYPE_UNSIGNED: case ND698_TYPE_ENUM:
        return 2;
    case ND698_TYPE_LONG: case ND698_TYPE_LONG_UNSIGNED:
    case ND698_TYPE_SCALER_UNIT: case ND698_TYPE_OI:
        return 3;
    case ND698_TYPE_DOUBLE_LONG: case ND698_TYPE_DOUBLE_LONG_UNSIGNED:
    case ND698_TYPE_OAD: case ND698_TYPE_OMD:
        return 5;
    case ND698_TYPE_LONG64: case ND698_TYPE_LONG64_UNSIGNED:
        return 9;
    case ND698_TYPE_DATE_TIME: return 11;
    case ND698_TYPE_DATE: case ND698_TYPE_COMDCB:
        return 6;
    case ND698_TYPE_TIME: case ND698_TYPE_TI:
        return 4;
    case ND698_TYPE_DATE_TIME_S: return 8;
    default:
        return 0;
    }
}

/* Decode the A-XDR length form at buf, bounded by remaining. Returns the
 * number of form bytes, or 0 for an invalid or truncated form. */
static uint8_t len_form(const uint8_t *buf, uint16_t remaining, uint16_t *len)
{
    if (remaining < 1u) {
        return 0;
    }
    if (buf[0] < 128u) {
        *len = buf[0];
        return 1;
    }
    if (buf[0] == 0x81u) {
        if (remaining < 2u) {
            return 0;
        }
        *len = buf[1];
        return 2;
    }
    if (buf[0] == 0x82u) {
        if (remaining < 3u) {
            return 0;
        }
        *len = (uint16_t)(((uint16_t)buf[1] << 8) | buf[2]);
        return 3;
    }
    *len = 0;
    return 0;
}

uint8_t axdr_decode(uint8_t type, const uint8_t *buf, uint16_t remaining,
                    uint16_t *len)
{
    uint16_t value = 0;
    uint8_t form;

    (void)type;
    form = (buf == NULL) ? 0u : len_form(buf, remaining, &value);
    if (form == 0u) {
        value = 0;
    }
    if (len != NULL) {
        *len = value;
    }
    return form;
}

uint8_t axdr_len_encode(uint8_t *buf, uint16_t len)
{
    if (len < 128u) {
        if (buf != NULL) {
            buf[0] = (uint8_t)len;
        }
        return 1;
    }
    if (len < 256u) {
        if (buf != NULL) {
            buf[0] = 0x81;
            buf[1] = (uint8_t)len;
        }
        return 2;
    }
    if (buf != NULL) {
        buf[0] = 0x82;
        buf[1] = (uint8_t)(len >> 8);
        buf[2] = (uint8_t)len;
    }
    return 3;
}

#define AXDR_LEN_MAX_DEPTH 12u

typedef struct {
    uint16_t start;
    uint16_t next;
    uint8_t left;
    uint8_t adjust;
} len_frame_t;

/* Byte length of one A-XDR value with its tag, or 0 when it does not fit.
 * Containers walk with a bounded explicit stack, never recursion. */
uint16_t axdr_get_len(const uint8_t *data, uint16_t remaining)
{
    len_frame_t stack[AXDR_LEN_MAX_DEPTH];
    uint16_t off = 0;
    uint16_t len = 0;
    uint16_t total = 0;
    uint16_t payload = 0;
    uint16_t form = 0;
    uint8_t depth = 0;

    if ((data == NULL) || (remaining == 0u)) {
        return 0;
    }
    for (;;) {
        uint16_t avail = (uint16_t)(remaining - off);
        uint16_t child = 0;
        uint8_t count = 0;
        uint8_t adjust = 0;
        uint8_t push = 0;
        uint8_t type;
        uint8_t num;

        if (avail == 0u) {
            return 0;
        }
        type = data[off];
        len = fixed_size(type);
        if (len != 0u) {
            if (len > avail) {
                return 0;
            }
        } else {
            switch (type) {
            case ND698_TYPE_ARRAY:
            case ND698_TYPE_STRUCTURE:
                if (avail < 2u) {
                    return 0;
                }
                num = data[off + 1];
                if (num == 0u) {
                    len = 2;
                } else {
                    push = 1;
                    child = (uint16_t)(off + 2);
                    count = num;
                }
                break;
            case ND698_TYPE_REGION:
                if (avail < 2u) {
                    return 0;
                }
                push = 1;
                child = (uint16_t)(off + 1);
                count = 2;
                break;
            case ND698_TYPE_RSD:
                if (avail < 2u) {
                    return 0;
                }
                num = data[off + 1];
                if (num == 0u) {
                    len = 1;
                } else if (num == 9u) {
                    len = 2;
                } else if ((num == 1u) || (num == 2u)) {
                    if (avail < 7u) {
                        return 0;
                    }
                    push = 1;
                    child = (uint16_t)(off + 6);
                    count = (num == 1u) ? 1u : 3u;
                    adjust = 1; /* the legacy RSD count omits the subtype */
                } else {
                    return 0;
                }
                break;
            case ND698_TYPE_CSD:
                if (avail < 6u) {
                    return 0;
                }
                len = 6;
                if (data[off + 1] == 1u) {
                    if (avail < 7u) {
                        return 0;
                    }
                    total = (uint16_t)(7u + (uint16_t)data[off + 6] * 4u);
                    if (total > avail) {
                        return 0;
                    }
                    len = total;
                }
                break;
            case ND698_TYPE_SID:
            case ND698_TYPE_SID_MAC:
                if (avail < 6u) {
                    return 0;
                }
                form = len_form(data + off + 5, (uint16_t)(avail - 5u),
                                &payload);
                if ((form == 0u) || (payload > avail - 5u - form)) {
                    return 0;
                }
                total = (uint16_t)(5u + form + payload);
                if (type == ND698_TYPE_SID_MAC) {
                    form = len_form(data + off + total,
                                    (uint16_t)(avail - total), &payload);
                    if ((form == 0u)
                        || (payload > (uint16_t)(avail - total - form))) {
                        return 0;
                    }
                    total = (uint16_t)(total + form + payload);
                }
                len = total;
                break;
            case ND698_TYPE_ROAD:
                if (avail < 5u) {
                    return 0;
                }
                num = data[off + 4];
                if ((uint16_t)(5u + (uint16_t)num * 4u) > avail) {
                    return 0;
                }
                len = (uint16_t)(4u + (uint16_t)num * 4u);
                break;
            case ND698_TYPE_RCSD:
                len = 1;
                if (avail < 2u) {
                    return 0;
                }
                num = data[off + 1];
                while (num-- > 0u) {
                    if (avail < (uint16_t)(len + 2u)) {
                        return 0;
                    }
                    type = data[off + 1u + len];
                    len = (uint16_t)(len + 5u);
                    if (type == 1u) {
                        if (avail < (uint16_t)(len + 2u)) {
                            return 0;
                        }
                        type = data[off + 1u + len];
                        len = (uint16_t)(len + (uint16_t)type * 4u);
                    }
                    if (len > avail) {
                        return 0;
                    }
                }
                break;
            case ND698_TYPE_BIT_STRING:
            case ND698_TYPE_OCTET_STRING:
            case ND698_TYPE_VISIBLE_STRING:
            case ND698_TYPE_UTF8_STRING:
            case ND698_TYPE_TSA:
            case ND698_TYPE_MAC:
            case ND698_TYPE_RN:
                form = len_form(data + off + 1, (uint16_t)(avail - 1u),
                                &payload);
                if (form == 0u) {
                    return 0;
                }
                total = (uint16_t)(1u + form);
                if (type == ND698_TYPE_BIT_STRING) {
                    payload = (uint16_t)((payload + 7u) / 8u);
                }
                if (payload > (uint16_t)(avail - total)) {
                    return 0;
                }
                len = (uint16_t)(total + payload);
                break;
            default:
                return 0;
            }
        }

        if (push != 0u) {
            if (depth >= AXDR_LEN_MAX_DEPTH) {
                return 0;
            }
            stack[depth].start = off;
            stack[depth].next = child;
            stack[depth].left = count;
            stack[depth].adjust = adjust;
            depth++;
            off = child;
            continue;
        }
        for (;;) {
            len_frame_t *frame;

            if (len > (uint16_t)(remaining - off)) {
                return 0;
            }
            if (depth == 0u) {
                return len;
            }
            total = (uint16_t)(off + len);
            frame = &stack[depth - 1u];
            if (frame->next != off) {
                return 0;
            }
            frame->next = total;
            frame->left--;
            if (frame->left != 0u) {
                off = total;
                break;
            }
            len = (uint16_t)(total - frame->start - frame->adjust);
            off = frame->start;
            depth--;
        }
    }
}

uint32_t nd_dl698_ti_to_second(uint8_t unit, uint16_t interval)
{
    static const uint32_t unit_seconds[6] = {
        1u, 60u, 3600u, 86400u, 86400u * 30u, 86400u * 365u
    };

    if (unit >= 6u) {
        return 0;
    }
    return (uint32_t)interval * unit_seconds[unit];
}
