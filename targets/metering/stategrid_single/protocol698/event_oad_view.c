#include "targets/metering/stategrid_single/protocol698/event_oad_view.h"

#include "domains/telemetry/events/event_id.h"
#include "domains/telemetry/events/record_capture.h"

/* Consecutive event ids share one OAD; pairs advance the start/end mode,
 * longer runs advance the OAD scheme, and freeze rows carry mode 0. */
typedef struct {
    uint32_t oad;
    uint8_t first;
    uint8_t last;
    uint8_t mode;
    uint8_t flags;
} event_range_t;

#define EV_SEQ   1u
#define EV_PAIR  2u
#define EV_SCHEM 4u

static const event_range_t k_event_ranges[] = {
    { 0x30050700u, OverCurrentAS, OverCurrentAE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x30110200u, PowerOffS, PowerOffE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x30120200u, MeterWrS, MeterWrR, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x30130200u, MeterClrS, MeterClrS, ND_RECORD_CAPTURE_START_MODE, 0 },
    { 0x30150200u, EventClrS, EventClrS, ND_RECORD_CAPTURE_START_MODE, 0 },
    { 0x30160200u, SetTimeS, SetTimeS, ND_RECORD_CAPTURE_START_MODE, 0 },
    { 0x30170200u, DayTabWrS, BillDayWrS, ND_RECORD_CAPTURE_START_MODE, EV_SEQ },
    { 0x301B0200u, CoverOpenS, CoverOpenE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x301F0200u, SwitchOffS, ActCombWrS, ND_RECORD_CAPTURE_START_MODE, EV_SEQ },
    { 0x30240200u, FeeTabWrS, RefundS, ND_RECORD_CAPTURE_START_MODE, EV_SEQ },
    { 0x302B0200u, SwitchErrS, SwitchErrE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x302C0200u, PowerAbnormalS, PowerAbnormalE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x302E0200u, RTCErrS, RTCErrE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x302F0200u, EmuErrS, EmuErrE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x303C0200u, BroadcastTimeS, BroadcastTimeS, ND_RECORD_CAPTURE_START_MODE, 0 },
    { 0x30400200u, ZeroLineErrS, ZeroLineErrE, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0xFF310000u, MeterWr645S, MeterWr645R, ND_RECORD_CAPTURE_START_MODE, EV_PAIR },
    { 0x50020200u, MinuteFreeze1, MinuteFreeze8, 0u, EV_SCHEM },
    { 0x50030200u, HourFreeze, MonthFreeze, 0u, EV_SEQ },
    { 0x50080200u, SeasonTabCutFreeze, StepCutFreeze, 0u, EV_SEQ },
    { 0x50110200u, StepBillFreeze, StepBillFreeze, 0u, 0 },
    { 0x50000200u, InstantFreeze, InstantFreeze, 0u, 0 },
};

int nd_event_catalog_lookup(uint16_t record_id, nd_event_catalog_entry_t *entry)
{
    if (entry == 0) {
        return 0;
    }
    for (unsigned i = 0; i < sizeof(k_event_ranges) / sizeof(k_event_ranges[0]); i++) {
        const event_range_t *row = &k_event_ranges[i];
        if ((record_id < row->first) || (record_id > row->last)) {
            continue;
        }
        uint8_t off = (uint8_t)(record_id - row->first);
        uint32_t oad = row->oad;
        uint8_t mode = row->mode;
        if (row->flags == EV_PAIR) {
            mode = (uint8_t)(mode + off);
        } else if (row->flags == EV_SEQ) {
            oad += (uint32_t)off << 16;
        } else if (row->flags == EV_SCHEM) {
            oad += (uint32_t)off << 13;
            mode = off;
        }
        entry->oad = oad;
        entry->mode = mode;
        return 1;
    }
    return 0;
}

uint8_t nd_event_close_uses_poweron(uint32_t oad)
{
    return (uint8_t)((oad & 0xFFu) == 0xAAu);
}

uint8_t nd_program_list_sets_time_698(uint32_t oad)
{
    return (uint8_t)(oad == 0x40000200u);
}

uint8_t nd_program_list_sets_time_645(uint32_t oad)
{
    return (uint8_t)(oad == 0x04000101u || oad == 0x04000102u
                     || oad == 0x0400010Cu);
}
