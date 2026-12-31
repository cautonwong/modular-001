#include "components/protocol/dl698/nd698_link_seams.h"
#include <stddef.h>
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"
/* Fixed wire size per scalar tag, tag byte included; 0 means not fixed. */
static const uint8_t k_axdr_fixed[32] = {
    1, 0, 0, 2, 0, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 2,
    3, 2, 3, 0, 9, 9, 2, 0, 0, 11, 6, 4, 8, 0, 0, 0
};
/* Tags 80..95: OI, OAD, ROAD, OMD, TI, TSA, MAC, RN, REGION, SCALER_UNIT,
 * RSD, CSD, MS, SID, SID_MAC, COMDCB. */
static const uint8_t k_axdr_fixed_high[16] = {
    3, 5, 0, 5, 4, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 6
};
static uint8_t fixed_size(uint8_t tag)
{
    if (tag < 32u) {
        return k_axdr_fixed[tag];
    }
    return ((tag < ND698_TYPE_OI) || (tag > ND698_TYPE_COMDCB))
               ? 0u
               : k_axdr_fixed_high[tag - ND698_TYPE_OI];
}
/* Bit string, octet/visible/utf8 string and the TSA/MAC/RN family carry a
 * length form after the tag. */
static uint8_t varlen_tag(uint8_t tag)
{
    static const uint16_t low = (1u << ND698_TYPE_BIT_STRING)
                                | (1u << ND698_TYPE_OCTET_STRING)
                                | (1u << ND698_TYPE_VISIBLE_STRING)
                                | (1u << ND698_TYPE_UTF8_STRING);
    if (tag < 16u) {
        return (uint8_t)((low >> tag) & 1u);
    }
    return (uint8_t)((tag >= ND698_TYPE_TSA) && (tag <= ND698_TYPE_RN));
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
    if ((buf[0] != 0x81u) && (buf[0] != 0x82u)) {
        *len = 0;
        return 0;
    }
    if (remaining < (uint16_t)(buf[0] - 0x7fu)) {
        return 0;
    }
    *len = (buf[0] == 0x81u)
               ? buf[1]
               : (uint16_t)(((uint16_t)buf[1] << 8) | buf[2]);
    return (uint8_t)(buf[0] - 0x7fu);
}
/* Length-prefixed value: prefix bytes then length form and payload. */
static uint16_t varlen_len(const uint8_t *data, uint16_t remaining,
                           uint16_t prefix)
{
    uint16_t payload = 0;
    uint16_t form;
    form = (uint16_t)len_form(data + prefix,
                              (uint16_t)(remaining - prefix), &payload);
    if ((form == 0u)
        || (payload > (uint16_t)(remaining - prefix - form))) {
        return 0;
    }
    return (uint16_t)(prefix + form + payload);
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
    uint16_t start; /* first byte after the tag, adjusted per type */
    uint16_t next;
    uint8_t left;
} len_frame_t;
/* Byte length of one A-XDR value with its tag, or 0 when it does not fit.
 * Containers walk with a bounded explicit stack, never recursion. */
uint16_t axdr_rcsd_body_len(const uint8_t *data, uint16_t remaining)
{
    uint8_t num;
    uint16_t len = 1u;
    if (remaining == 0u) {
        return 0;
    }
    num = data[0];
    while (num-- > 0u) {
        if ((uint32_t)len + 5u > remaining) {
            return 0;
        }
        uint8_t type = data[len];
        len = (uint16_t)(len + 5u);
        if (type == 1u) {
            if (len >= remaining) {
                return 0;
            }
            uint16_t total = (uint16_t)(1u + (uint16_t)data[len] * 4u);
            if (total > (uint16_t)(remaining - len)) {
                return 0;
            }
            len = (uint16_t)(len + total);
        }
    }
    return len;
}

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
                total = varlen_len(data + off, avail, 5u);
                if (total == 0u) {
                    return 0;
                }
                if (type == ND698_TYPE_SID_MAC) {
                    form = varlen_len(data + off + total,
                                      (uint16_t)(avail - total), 0u);
                    if (form == 0u) {
                        return 0;
                    }
                    total = (uint16_t)(total + form);
                }
                len = total;
                break;
            case ND698_TYPE_ROAD:
                /* ROAD is tag, OAD, count byte, then count OADs; the count
                 * sits at off+5 and the count byte itself is part of the
                 * wire length. */
                if (avail < 6u) {
                    return 0;
                }
                num = data[off + 5];
                total = (uint16_t)(6u + (uint16_t)num * 4u);
                if (total > avail) {
                    return 0;
                }
                len = total;
                break;
            case ND698_TYPE_RCSD:
                total = axdr_rcsd_body_len(data + off + 1u, (uint16_t)(avail - 1u));
                if (total == 0u) {
                    return 0;
                }
                len = (uint16_t)(1u + total);
                break;
            default:
                if (varlen_tag(type) == 0u) {
                    return 0;
                }
                if (type != ND698_TYPE_BIT_STRING) {
                    total = varlen_len(data + off, avail, 1u);
                    if (total == 0u) {
                        return 0;
                    }
                    len = total;
                    break;
                }
                form = len_form(data + off + 1, (uint16_t)(avail - 1u),
                                &payload);
                if (form == 0u) {
                    return 0;
                }
                total = (uint16_t)(1u + form);
                payload = (uint16_t)((payload + 7u) / 8u);
                if (payload > (uint16_t)(avail - total)) {
                    return 0;
                }
                len = (uint16_t)(total + payload);
                break;
            }
        }
        if (push != 0u) {
            if (depth >= AXDR_LEN_MAX_DEPTH) {
                return 0;
            }
            stack[depth].start = (uint16_t)(off + adjust);
            stack[depth].next = child;
            stack[depth].left = count;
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
            len = (uint16_t)(total - frame->start);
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

__attribute__((weak)) int nd698_link_record_read(
    void *ctx, const nd_dl698_record_req_t *req, nd_dl698_record_rsp_t *rsp)
{ (void)ctx; (void)req; if (rsp != NULL) rsp->dar = DAR_OTHERS_ERROR; return -1; }
