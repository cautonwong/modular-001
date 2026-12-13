/* libFuzzer target: the 698 ESAM mechanism-field parser. It runs for every
 * verification choice and for offset 0 and 4 because the mechanism fields
 * follow either the inner APDU start or the SID (four bytes). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dl698/nd698_esam.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const uint16_t offsets[] = { 0u, 4u };

    if (size == 0u || size > 0xFFFFu) {
        return 0;
    }
    for (uint8_t verification = 0; verification <= 3u; verification++) {
        for (size_t index = 0; index < sizeof(offsets) / sizeof(offsets[0]);
             index++) {
            nd698_esam_fields_t fields;

            if (offsets[index] >= size) {
                continue;
            }
            memset(&fields, 0, sizeof(fields));
            (void)nd698_esam_parse((nd_span_t){ data, (uint16_t)size },
                                   offsets[index], data[0], verification,
                                   (uint8_t)(data[0] & 1u),
                                   (uint8_t)((data[0] >> 1) & 1u), &fields);
        }
    }
    return 0;
}
