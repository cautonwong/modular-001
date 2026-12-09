#include "domains/common/power_fsm.h"

#include <stddef.h>

struct nd_power_fsm {
    nd_power_state_t state;
    nd_wakeup_reasons_t wakeup_reasons;
    nd_power_active_t active_mask;
    uint8_t delta_pending;   /* a brownout committed the delta, not yet acked */
    uint8_t lvd_active;      /* brownout latch: set on BROWNOUT, cleared on LVD */
    uint8_t ac_in_brownout;  /* AC came back after this brownout began */
};

_Static_assert(sizeof(struct nd_power_fsm) <= sizeof(nd_power_fsm_storage_t),
               "power fsm storage too small");

nd_power_fsm_t *nd_power_fsm_init(nd_power_fsm_storage_t *storage)
{
    struct nd_power_fsm *fsm = (struct nd_power_fsm *)storage;

    if (storage == NULL) {
        return NULL;
    }
    *fsm = (struct nd_power_fsm){ .state = ND_POWER_RUN_FULL };
    return fsm;
}

nd_power_state_t nd_power_fsm_state(const nd_power_fsm_t *fsm)
{
    return fsm != NULL ? fsm->state : ND_POWER_RUN_FULL;
}

nd_power_active_t nd_power_fsm_mask(const nd_power_fsm_t *fsm)
{
    return fsm != NULL ? fsm->active_mask : 0u;
}

nd_wakeup_reasons_t nd_power_fsm_wakeup_reasons(const nd_power_fsm_t *fsm)
{
    return fsm != NULL ? fsm->wakeup_reasons : 0u;
}

int nd_power_fsm_hold(nd_power_fsm_t *fsm, nd_power_active_t bit)
{
    if (fsm == NULL || bit == 0u || (bit & ~ND_ACTIVE_MASK_ALL) != 0u) {
        return -1;
    }
    fsm->active_mask |= bit;
    return 0;
}

int nd_power_fsm_release(nd_power_fsm_t *fsm, nd_power_active_t bit)
{
    if (fsm == NULL || bit == 0u || (bit & ~ND_ACTIVE_MASK_ALL) != 0u) {
        return -1;
    }
    fsm->active_mask &= ~bit;
    return 0;
}

int nd_power_fsm_active(const nd_power_fsm_t *fsm, nd_power_active_t bit)
{
    return fsm != NULL && (fsm->active_mask & bit) != 0u;
}

int nd_power_fsm_sleep_allowed(const nd_power_fsm_t *fsm, int rings_empty)
{
    if (fsm == NULL || !rings_empty) {
        return 0;
    }
    if (fsm->state != ND_POWER_RUN_FULL
        && fsm->state != ND_POWER_RUN_LOW_POWER) {
        return 0;
    }
    return fsm->active_mask == 0u && fsm->delta_pending == 0u;
}

nd_power_effects_t nd_power_fsm_dispatch(nd_power_fsm_t *fsm,
                                         const nd_power_event_t *event,
                                         int rings_empty)
{
    nd_power_effects_t effects = 0u;

    if (fsm == NULL || event == NULL) {
        return 0u;
    }
    switch (event->kind) {
    case ND_POWER_EVENT_AC_LOST:
        fsm->wakeup_reasons &= ~ND_WAKE_AC_RESTORE;
        fsm->ac_in_brownout = 0u;
        if (fsm->state == ND_POWER_RUN_FULL) {
            fsm->state = ND_POWER_RUN_LOW_POWER;
        } else if (fsm->state == ND_POWER_DEEP_SLEEP) {
            fsm->state = ND_POWER_RUN_LOW_POWER;
            effects |= ND_POWER_EFFECT_WAKE_FAST;
        }
        break;
    case ND_POWER_EVENT_AC_RESTORED:
        fsm->wakeup_reasons |= ND_WAKE_AC_RESTORE;
        /* Latch the restore for the pending commit; a brownout clears the
         * latch on entry, so a restore from before it cannot count. */
        fsm->ac_in_brownout = 1u;
        if (fsm->delta_pending != 0u) {
            /* BrownoutPreempts: the commit finishes before waking. */
            break;
        }
        if (fsm->state == ND_POWER_DEEP_SLEEP) {
            effects |= ND_POWER_EFFECT_WAKE_FAST;
        }
        fsm->state = ND_POWER_RUN_FULL;
        break;
    case ND_POWER_EVENT_BROWNOUT:
        fsm->wakeup_reasons |= ND_WAKE_BROWNOUT;
        fsm->state = ND_POWER_BROWNOUT_SAVING;
        /* Every brownout re-arms the LVD latch and forgets an AC restore
         * that happened before it. */
        fsm->lvd_active = 1u;
        fsm->ac_in_brownout = 0u;
        effects |= ND_POWER_EFFECT_GATE_NONESSENTIAL;
        effects |= ND_POWER_EFFECT_WAKE_FAST;
        if (fsm->delta_pending == 0u) {
            effects |= ND_POWER_EFFECT_COMMIT_DELTA;
        }
        fsm->delta_pending = 1u;
        break;
    case ND_POWER_EVENT_LVD_CLEARED:
        if (fsm->state == ND_POWER_BROWNOUT_SAVING) {
            fsm->lvd_active = 0u;
            if (fsm->delta_pending == 0u) {
                fsm->state = ND_POWER_RUN_LOW_POWER;
            }
        }
        break;
    case ND_POWER_EVENT_WAKEUP:
        fsm->wakeup_reasons |= event->value;
        if ((event->value & ND_WAKE_AC_RESTORE) != 0u) {
            fsm->ac_in_brownout = 1u;
        }
        if (fsm->state == ND_POWER_DEEP_SLEEP) {
            fsm->state = ND_POWER_RUN_LOW_POWER;
            effects |= ND_POWER_EFFECT_WAKE_FAST;
        }
        break;
    case ND_POWER_EVENT_SLEEP_REQUEST:
        if (nd_power_fsm_sleep_allowed(fsm, rings_empty)) {
            fsm->state = ND_POWER_DEEP_SLEEP;
            effects |= ND_POWER_EFFECT_ENTER_DEEP_SLEEP;
        } else {
            effects |= ND_POWER_EFFECT_REJECT_SLEEP;
        }
        break;
    case ND_POWER_EVENT_CLOCK_FAULT:
        fsm->wakeup_reasons |= (event->value != 0u) ? event->value
                                                    : ND_WAKE_CLOCK_FAULT;
        effects |= ND_POWER_EFFECT_EMIT_CLOCK_FAULT;
        break;
    case ND_POWER_EVENT_JOB_STARTED:
        if (nd_power_fsm_hold(fsm, event->value) != 0) {
            return 0u;
        }
        if (fsm->state == ND_POWER_DEEP_SLEEP) {
            fsm->state = ND_POWER_RUN_LOW_POWER;
            effects |= ND_POWER_EFFECT_WAKE_FAST;
        }
        break;
    case ND_POWER_EVENT_JOB_FINISHED:
        (void)nd_power_fsm_release(fsm, event->value);
        break;
    case ND_POWER_EVENT_DELTA_COMMITTED:
        fsm->delta_pending = 0u;
        if (fsm->state == ND_POWER_BROWNOUT_SAVING) {
            if (fsm->ac_in_brownout != 0u) {
                fsm->state = ND_POWER_RUN_FULL;
            } else if (fsm->lvd_active == 0u) {
                fsm->state = ND_POWER_RUN_LOW_POWER;
            }
        }
        break;
    default:
        break;
    }
    return effects;
}
