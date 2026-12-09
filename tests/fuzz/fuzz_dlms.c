/* libFuzzer target: DLMS A-XDR reader (skip/value/octets) and the AARQ/AARE
 * APDU decoders. The reader is stepped like a consumer: one tag, one field or
 * one whole skipped value per iteration, bounded in count so a recursive
 * array cannot run longer than the input allows. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dlms/include/nd_axdr.h"
#include "components/protocol/dlms/include/nd_dlms_apdu.h"

static void drive_reader(const uint8_t *data, size_t size)
{
    uint8_t octets[64];
    nd_axdr_reader_t reader;

    nd_axdr_reader_init(&reader, data, size);
    for (unsigned step = 0; step < 64u && nd_axdr_reader_ok(&reader); step++) {
        uint8_t tag = nd_axdr_get_tag(&reader);

        switch (tag & 7u) {
        case 0u:
            (void)nd_axdr_get_length(&reader);
            break;
        case 1u:
            (void)nd_axdr_get_u8(&reader);
            break;
        case 2u:
            (void)nd_axdr_get_u16(&reader);
            break;
        case 3u:
            (void)nd_axdr_get_u32(&reader);
            break;
        case 4u:
            (void)nd_axdr_get_i16(&reader);
            break;
        case 5u: {
            uint16_t length = nd_axdr_get_length(&reader);
            if (length > sizeof(octets)) {
                length = (uint16_t)sizeof(octets);
            }
            nd_axdr_get_octets(&reader, octets, length);
            break;
        }
        default:
            (void)nd_axdr_skip_value(&reader);
            break;
        }
    }
    (void)nd_axdr_remaining(&reader);
    (void)nd_axdr_reader_ok(&reader);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    nd_dlms_aarq_t aarq;
    nd_dlms_aare_t aare;

    if (size == 0u) {
        return 0;
    }
    drive_reader(data, size);
    (void)nd_dlms_apdu_decode_aarq(data, size, &aarq);
    (void)nd_dlms_apdu_decode_aare(data, size, &aare);
    return 0;
}
