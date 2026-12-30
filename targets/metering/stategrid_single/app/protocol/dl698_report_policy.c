#include "targets/metering/stategrid_single/app/protocol/dl698_report_policy.h"
#include <string.h>

static const uint32_t report_channel_oads[4] = {
    0xF2020201u, 0xF2010201u, 0xF2090201u, 0xF2010202u,
};

static uint32_t channel_oad(uint16_t channel)
{
    return (channel < 4u) ? report_channel_oads[channel] : 0u;
}

static const uint8_t flag_scheme_mask[4] = {
    0u, 0x03u, 0x0Cu, 0x0Fu,
};

int nd_report_flag_matches(uint8_t report_flag, uint8_t scheme)
{
    if ((report_flag > 3u) || ((uint8_t)(scheme - 1u) > 3u)) {
        return 0;
    }
    return (int)((flag_scheme_mask[report_flag] >> (scheme - 1u)) & 1u);
}

int nd_report_channel_enabled(uint16_t channel, const uint8_t *buffer,
                              size_t length)
{
    uint32_t expected = channel_oad(channel);
    uint8_t count;
    uint8_t i;

    if ((buffer == NULL) || (length < 1u) || (expected == 0u)) {
        return 0;
    }

    count = buffer[0];
    if (((uint8_t)(count - 1u) > 3u)
        || (length < (size_t)(1u + 4u * count))) {
        return 0;
    }

    for (i = 0; i < count; i++) {
        const uint8_t *p = buffer + 1u + 4u * i;
        uint32_t oad;
        memcpy(&oad, p, sizeof(oad));

        if (oad == expected) {
            return 1;
        }
    }
    return 0;
}

int nd_report_2015_enabled(uint32_t configured_mask, uint32_t state_mask)
{
    return (configured_mask & state_mask) != 0u;
}

int nd_report_3011_active_allowed(uint8_t event_type, uint8_t report_flag,
                                  uint8_t report_mode, int has_start_record)
{
    if (report_mode != ND_REPORT_MODE_ACTIVE) {
        return 0;
    }
    if (event_type == 1u) {
        return has_start_record
               && ((report_flag == ND_REPORT_FLAG_END)
                   || (report_flag == ND_REPORT_FLAG_ALL));
    }
    return (report_flag == ND_REPORT_FLAG_START)
           || (report_flag == ND_REPORT_FLAG_ALL);
}

uint32_t nd_report_3320_variant(uint32_t oad, unsigned index)
{
    return ((oad & 0xffff1fffu) + 0x100u * index) & 0xffff1fffu;
}
