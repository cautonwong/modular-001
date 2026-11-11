#include "domain/events/record_capture.h"

uint32_t nd_record_capture_oad(nd_record_capture_kind_t kind, uint32_t oad,
                               uint8_t program_first_is_time_set)
{
    switch (kind) {
    case ND_RECORD_CAPTURE_SET_TIME:
        if (oad == 0x201E0200u) {
            oad = 0x40002200u;
        } else if (oad == 0x20200200u) {
            oad = 0x40008200u;
        }
        break;
    case ND_RECORD_CAPTURE_PROGRAM:
        if (oad == 0x201E0200u && program_first_is_time_set) {
            oad = 0x40002200u;
        }
        break;
    default:
        if (oad == 0x40002200u) {
            oad = 0x201E0200u;
        } else if (oad == 0x40008200u) {
            oad = 0x20200200u;
        }
        break;
    }

    if ((oad & 0xF0000F00u) == 0x00000200u) {
        oad += 0x00000200u;
    }
    return oad;
}
