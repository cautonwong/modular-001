/* Trace conformance adapter for formal/tla/replay/PowerSleepTrace.tla.
 * Reads one command per line and prints the production FSM observation.
 * The trace itself comes from replay.py; this file never decides a verdict. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "domains/common/power_fsm.h"

static nd_power_fsm_storage_t storage;
static nd_power_fsm_t *fsm;
static int ring_empty = 1;

static void observe(nd_power_effects_t effects)
{
    printf("STATE %d MASK %u RING %d EFFECTS %u WAKE %u\n",
           (int)nd_power_fsm_state(fsm), (unsigned)nd_power_fsm_mask(fsm),
           ring_empty, (unsigned)effects,
           (unsigned)nd_power_fsm_wakeup_reasons(fsm));
    fflush(stdout);
}

int main(void)
{
    char command[32];
    unsigned value;
    nd_power_event_t event = {0};
    nd_power_effects_t effects;

    fsm = nd_power_fsm_init(&storage);
    while (scanf("%31s", command) == 1) {
        effects = 0u;
        if (strcmp(command, "INIT") == 0) {
            fsm = nd_power_fsm_init(&storage);
            ring_empty = 1;
        } else if (strcmp(command, "POST_EVENT") == 0) {
            ring_empty = 0;
        } else if (strcmp(command, "POLL_EVENT") == 0) {
            ring_empty = 1;
        } else if (strcmp(command, "JOB_START") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            event.kind = ND_POWER_EVENT_JOB_STARTED;
            event.value = value;
            effects = nd_power_fsm_dispatch(fsm, &event, ring_empty);
        } else if (strcmp(command, "JOB_END") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            event.kind = ND_POWER_EVENT_JOB_FINISHED;
            event.value = value;
            effects = nd_power_fsm_dispatch(fsm, &event, ring_empty);
        } else if (strcmp(command, "SLEEP_REQUEST") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            event.kind = ND_POWER_EVENT_SLEEP_REQUEST;
            effects = nd_power_fsm_dispatch(fsm, &event, (int)value);
        } else if (strcmp(command, "BROWNOUT") == 0) {
            event.kind = ND_POWER_EVENT_BROWNOUT;
            effects = nd_power_fsm_dispatch(fsm, &event, ring_empty);
        } else if (strcmp(command, "DELTA_COMMITTED") == 0) {
            event.kind = ND_POWER_EVENT_DELTA_COMMITTED;
            effects = nd_power_fsm_dispatch(fsm, &event, ring_empty);
        } else if (strcmp(command, "LVD_CLEARED") == 0) {
            event.kind = ND_POWER_EVENT_LVD_CLEARED;
            effects = nd_power_fsm_dispatch(fsm, &event, ring_empty);
        } else if (strcmp(command, "AC_RESTORE") == 0) {
            event.kind = ND_POWER_EVENT_AC_RESTORED;
            effects = nd_power_fsm_dispatch(fsm, &event, ring_empty);
        } else {
            fprintf(stderr, "unknown command %s\n", command);
            return 2;
        }
        observe(effects);
    }
    return 0;
}
