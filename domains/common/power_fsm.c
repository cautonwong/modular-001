#include "domains/common/power_fsm.h"

#include <stddef.h>

struct nd_power_fsm {
    nd_power_state_t state;
    nd_wakeup_reasons_t wakeup_reasons;
    nd_power_active_t active_mask;
    uint8_t delta_pending; /* 1 = pending, 2 = pending and LVD cleared */
};

_Static_assert(sizeof(struct nd_power_fsm) <= sizeof(nd_power_fsm_storage_t),
               "power fsm storage too small");

nd_power_fsm_t *nd_power_fsm_init(nd_power_fsm_storage_t *storage)
{
    struct nd_power_fsm *fsm = (struct nd_power_fsm *)storage;

    if (storage == NULL) {
        return NULL;
    }
    fsm->state = ND_POWER_RUN_FULL;
    fsm->wakeup_reasons = 0u;
    fsm->active_mask = 0u;
    fsm->delta_pending = 0u;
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
    uint32_t reason;

    if (fsm == NULL || event == NULL) {
        return 0u;
    }
    switch (event->kind) {
    case ND_POWER_EVENT_AC_LOST:
        fsm->wakeup_reasons &= ~ND_WAKE_AC_RESTORE;
        if (fsm->state == ND_POWER_RUN_FULL) {
            fsm->state = ND_POWER_RUN_LOW_POWER;
        } else if (fsm->state == ND_POWER_DEEP_SLEEP) {
            fsm->state = ND_POWER_RUN_LOW_POWER;
            effects |= ND_POWER_EFFECT_WAKE_FAST;
        }
        break;
    case ND_POWER_EVENT_AC_RESTORED:
        fsm->wakeup_reasons |= ND_WAKE_AC_RESTORE;
        if (fsm->delta_pending != 0u) {
            /* BrownoutPreempts: a pending delta implies BROWNOUT_SAVING and
             * the commit finishes before waking. */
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
        effects |= ND_POWER_EFFECT_GATE_NONESSENTIAL;
        effects |= ND_POWER_EFFECT_WAKE_FAST;
        if (fsm->delta_pending == 0u) {
            effects |= ND_POWER_EFFECT_COMMIT_DELTA;
        }
        fsm->delta_pending = 1u; /* a new brownout re-arms the LVD latch */
        break;
    case ND_POWER_EVENT_LVD_CLEARED:
        if (fsm->state == ND_POWER_BROWNOUT_SAVING) {
            if (fsm->delta_pending == 0u) {
                fsm->state = ND_POWER_RUN_LOW_POWER;
            } else {
                fsm->delta_pending = 2u;
            }
        }
        break;
    case ND_POWER_EVENT_WAKEUP:
        fsm->wakeup_reasons |= event->value;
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
        reason = event->value != 0u ? event->value : ND_WAKE_CLOCK_FAULT;
        fsm->wakeup_reasons |= reason;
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
        reason = fsm->delta_pending;
        fsm->delta_pending = 0u;
        if (fsm->state == ND_POWER_BROWNOUT_SAVING) {
            if ((fsm->wakeup_reasons & ND_WAKE_AC_RESTORE) != 0u) {
                fsm->state = ND_POWER_RUN_FULL;
            } else if (reason == 2u) {
                fsm->state = ND_POWER_RUN_LOW_POWER;
            }
        }
        break;
    default:
        break;
    }
    return effects;
}
