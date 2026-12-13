#ifndef ND_IDIS_SCHEDULER_H
#define ND_IDIS_SCHEDULER_H

#include <stdint.h>

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "domains/common/calendar.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_calendar.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.h"

/* The IDIS product configures one association calendar plus three extra
 * calendars; the dedup state keeps one slot per calendar. */
#define ND_IDIS_SCHEDULER_MAX_CALENDARS 4u
#define ND_IDIS_SCHEDULER_VALID 0x80u

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    /* Action index each calendar fired at this minute; bit i of fired_mask
     * says the slot is occupied for this minute. */
    uint8_t action_index[ND_IDIS_SCHEDULER_MAX_CALENDARS];
    uint8_t fired_mask; /* ND_IDIS_SCHEDULER_VALID | per-calendar bits */
    uint32_t executed;
} nd_idis_scheduler_state_t;

void nd_idis_scheduler_init(nd_idis_scheduler_state_t *state);

/*
 * Executes the activity calendar action whose start time equals now, once per
 * day and action. Returns 1 when a script ran, 0 when nothing is due, -1 on a
 * script failure.
 */
int nd_idis_scheduler_on_second(nd_idis_scheduler_state_t *state,
                                const nd_idis_calendar_state_t *calendar,
                                const nd_script_state_t *scripts,
                                void *port,
                                uint8_t client_sap,
                                const nd_datetime_t *now);

/* Runs the same action matching for every configured calendar instance. */
int nd_idis_scheduler_on_second_multi(
    nd_idis_scheduler_state_t *state,
    const nd_idis_calendar_state_t *const *calendars, uint8_t count,
    const nd_script_state_t *scripts, void *port,
    uint8_t client_sap, const nd_datetime_t *now);

#endif
