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
 * does not fit in remaining bytes. Never reads past data + remaining. */
uint16_t axdr_get_len(const uint8_t *data, uint16_t remaining)
{
    uint16_t total_len = 0;
    uint16_t data_len = 0;
    uint16_t form_len = 0;
    uint8_t num = 0;
    uint8_t type = 0;
    uint8_t tmp = 0;

    if (data == NULL || remaining == 0)
    {
        return 0;
    }
    type = data[0];

    switch (type)
    {
    case ND698_TYPE_NULL:
        return 1;

    case ND698_TYPE_ARRAY:
    case ND698_TYPE_STRUCTURE:
        if (remaining < 2)
        {
            return 0;
        }
        num = data[1];
        total_len = 2;
        while (num-- > 0)
        {
            if (total_len >= remaining)
            {
                return 0;
            }
            data_len = axdr_get_len(data + total_len,
                                    (uint16_t)(remaining - total_len));
            if (data_len == 0)
            {
                return 0;
            }
            total_len = (uint16_t)(total_len + data_len);
        }
        return total_len;

    case ND698_TYPE_BOOL:
    case ND698_TYPE_ENUM:
    case ND698_TYPE_INTEGER:
    case ND698_TYPE_UNSIGNED:
        return remaining >= 2 ? 2 : 0;

    case ND698_TYPE_LONG:
    case ND698_TYPE_LONG_UNSIGNED:
    case ND698_TYPE_SCALER_UNIT:
    case ND698_TYPE_OI:
        return remaining >= 3 ? 3 : 0;

    case ND698_TYPE_DOUBLE_LONG:
    case ND698_TYPE_DOUBLE_LONG_UNSIGNED:
    case ND698_TYPE_OAD:
    case ND698_TYPE_OMD:
        return remaining >= 5 ? 5 : 0;

    case ND698_TYPE_LONG64:
    case ND698_TYPE_LONG64_UNSIGNED:
        return remaining >= 9 ? 9 : 0;

    case ND698_TYPE_BIT_STRING:
    case ND698_TYPE_OCTET_STRING:
    case ND698_TYPE_VISIBLE_STRING:
    case ND698_TYPE_UTF8_STRING:
    case ND698_TYPE_TSA:
    case ND698_TYPE_MAC:
    case ND698_TYPE_RN:
        form_len = axdr_len_form_decode(data + 1,
                                        (uint16_t)(remaining - 1), &data_len);
        if (form_len == 0)
        {
            return 0;
        }
        total_len = (uint16_t)(1 + form_len);
        if (ND698_TYPE_BIT_STRING == type)
        {
            data_len = (uint16_t)((data_len + 7) / 8);
        }
        if (data_len > remaining - total_len)
        {
            return 0;
        }
        return (uint16_t)(total_len + data_len);

    case ND698_TYPE_DATE_TIME:
        return remaining >= 11 ? 11 : 0;

    case ND698_TYPE_DATE:
    case ND698_TYPE_COMDCB:
        return remaining >= 6 ? 6 : 0;

    case ND698_TYPE_TIME:
    case ND698_TYPE_TI:
        return remaining >= 4 ? 4 : 0;

    case ND698_TYPE_DATE_TIME_S:
        return remaining >= 8 ? 8 : 0;

    case ND698_TYPE_REGION:
        if (remaining < 2)
        {
            return 0;
        }
        data_len = axdr_get_len(data + 1, (uint16_t)(remaining - 1));
        if (data_len == 0)
        {
            return 0;
        }
        total_len = (uint16_t)(1 + data_len);
        if (total_len >= remaining)
        {
            return 0;
        }
        data_len = axdr_get_len(data + total_len,
                                (uint16_t)(remaining - total_len));
        if (data_len == 0)
        {
            return 0;
        }
        return (uint16_t)(total_len + data_len);

    case ND698_TYPE_RSD:
    {
        const uint8_t *rsd = data + 1;

        total_len = 1;
        if (remaining < 2)
        {
            return 0;
        }
        type = rsd[0];
        if (0 == type)
        {
            total_len = 1;
        }
        else if (1 == type)
        {
            total_len = (uint16_t)(total_len + 4);
            if (remaining < (uint16_t)(total_len + 2))
            {
                return 0;
            }
            data_len = axdr_get_len(&rsd[total_len],
                                    (uint16_t)(remaining - total_len - 1));
            if (data_len == 0)
            {
                return 0;
            }
            total_len = (uint16_t)(total_len + data_len);
        }
        else if (2 == type)
        {
            total_len = (uint16_t)(total_len + 4);
            for (uint8_t i = 0; i < 3; i++)
            {
                if (remaining < (uint16_t)(total_len + 2))
                {
                    return 0;
                }
                data_len = axdr_get_len(&rsd[total_len],
                                        (uint16_t)(remaining - total_len - 1));
                if (data_len == 0)
                {
                    return 0;
                }
                total_len = (uint16_t)(total_len + data_len);
            }
        }
        else if (9 == type)
        {
            total_len = (uint16_t)(total_len + 1);
        }
        else
        {
            return 0;
        }
        return total_len;
    }

    case ND698_TYPE_CSD:
        if (remaining < 6)
        {
            return 0;
        }
        total_len = 6;
        if (1 == data[1])
        {
            if (remaining < 7)
            {
                return 0;
            }
            total_len = (uint16_t)(7 + data[6] * 4);
            if (total_len > remaining)
            {
                return 0;
            }
        }
        return total_len;

    case ND698_TYPE_SID:
        if (remaining < 6)
        {
            return 0;
        }
        form_len = axdr_len_form_decode(data + 5,
                                        (uint16_t)(remaining - 5), &data_len);
        if (form_len == 0)
        {
            return 0;
        }
        total_len = (uint16_t)(5 + form_len);
        if (data_len > remaining - total_len)
        {
            return 0;
        }
        return (uint16_t)(total_len + data_len);

    case ND698_TYPE_SID_MAC:
        if (remaining < 6)
        {
            return 0;
        }
        form_len = axdr_len_form_decode(data + 5,
                                        (uint16_t)(remaining - 5), &data_len);
        if (form_len == 0)
        {
            return 0;
        }
        total_len = (uint16_t)(5 + form_len);
        if (data_len > remaining - total_len)
        {
            return 0;
        }
        total_len = (uint16_t)(total_len + data_len);
        if (total_len >= remaining)
        {
            return 0;
        }
        form_len = axdr_len_form_decode(data + total_len,
                                        (uint16_t)(remaining - total_len),
                                        &data_len);
        if (form_len == 0 || data_len > remaining - total_len - form_len)
        {
            return 0;
        }
        return (uint16_t)(total_len + form_len + data_len);

    case ND698_TYPE_ROAD:
        if (remaining < 5)
        {
            return 0;
        }
        num = data[4];
        if ((uint16_t)(5 + num * 4) > remaining)
        {
            return 0;
        }
        return (uint16_t)(4 + num * 4);

    case ND698_TYPE_RCSD:
    {
        uint16_t len = 1;
        uint8_t count;

        if (remaining < 2)
        {
            return 0;
        }
        count = data[1];
        while (count-- > 0)
        {
            if (remaining < (uint16_t)(len + 2))
            {
                return 0;
            }
            type = data[1 + len];
            len = (uint16_t)(len + 5);
            if (1 == type)
            {
                if (remaining < (uint16_t)(len + 2))
                {
                    return 0;
                }
                tmp = data[1 + len];
                len = (uint16_t)(len + tmp * 4);
            }
            if (len > remaining)
            {
                return 0;
            }
        }
        return len;
    }

    default:
        return 0;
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

