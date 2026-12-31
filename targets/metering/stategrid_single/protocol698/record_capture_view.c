#include "targets/metering/stategrid_single/protocol698/record_capture_view.h"

uint32_t nd_record_capture_oad(nd_record_capture_kind_t kind, uint32_t oad,
                               uint8_t program_first_is_time_set)
{
    uint32_t a = 0x201E0200u;
    uint32_t b = 0x40002200u;

    if (kind == ND_RECORD_CAPTURE_SET_TIME) {
        if (oad == a) {
            oad = b;
        } else if (oad == 0x20200200u) {
            oad = 0x40008200u;
        }
    } else if (kind == ND_RECORD_CAPTURE_PROGRAM) {
        if (oad == a && program_first_is_time_set) {
            oad = b;
        }
    } else {
        if (oad == b) {
            oad = a;
        } else if (oad == 0x40008200u) {
            oad = 0x20200200u;
        }
    }
    if ((oad & 0xF0000F00u) == 0x00000200u) {
        oad += 0x00000200u;
    }
    return oad;
}

/* Compact 16-bit OI+sub keys for fixed-visibility OADs:
 *   key = (oi_hi << 8) | oi_lo for 0xXXYY0200, or exact checks for 0x33xx020x / 0xFFFE000x. */
static const uint16_t k_end_hidden_0200[] = {
    0x201Eu, 0x2022u, 0x2024u, 0x3300u,
};

uint8_t nd_record_capture_visible(uint8_t mode, uint32_t oad,
                                  nd_record_kind_t record_kind)
{
    if (record_kind == ND_RECORD_KIND_SET_TIME) {
        return 1u;
    }

    uint16_t oi = (uint16_t)(oad >> 16);
    uint16_t lo = (uint16_t)oad;

    if (lo == 0x0200u) {
        if (oi == 0x2021u || oi == 0x2023u) {
            return 1u;
        }
        if (oi == 0x2020u) {
            return (uint8_t)(mode != ND_RECORD_CAPTURE_START_MODE
                             && record_kind != ND_RECORD_KIND_METER_WR
                             && record_kind != ND_RECORD_KIND_METER_WR_645);
        }
        for (uint8_t i = 0u; i < 4u; i++) {
            if (oi == k_end_hidden_0200[i]) {
                return (uint8_t)(mode != ND_RECORD_CAPTURE_END_MODE);
            }
        }
    } else if (oad == 0x33020206u || oad == 0xFFFE0000u) {
        return 1u;
    } else if (oad == 0xFFFE0001u
               || (lo == 0x0206u && (oi == 0x3311u || oi == 0x330Cu))
               || ((oad - 0x33100206u) <= 3u)
               || ((oad & ~0x00010001u) == 0x33140206u)) {
        return (uint8_t)(mode != ND_RECORD_CAPTURE_END_MODE);
    }

    uint8_t scheme = (uint8_t)((oad >> 13) & 0x07u);
    if (mode == ND_RECORD_CAPTURE_START_MODE) {
        return (uint8_t)(scheme == 1u || scheme == 2u || scheme >= 5u);
    }
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        if (record_kind == ND_RECORD_KIND_METER_WR_R
            || record_kind == ND_RECORD_KIND_METER_WR_645_R) {
            return 0u;
        }
        return (uint8_t)(scheme >= 3u);
    }
    return (uint8_t)(mode == scheme);
}
