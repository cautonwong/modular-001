#ifndef ND_DOMAIN_COMMON_POWER_FSM_H
#define ND_DOMAIN_COMMON_POWER_FSM_H

#include <stdint.h>

/* Power state is owned here, not by target booleans. Effects are returned to
 * the caller; this module never touches hardware, clocks or OS primitives.
 * The FSM body is opaque; the caller owns storage. */

typedef enum {
    ND_POWER_RUN_FULL = 0,
    ND_POWER_RUN_LOW_POWER,
    ND_POWER_BROWNOUT_SAVING,
    ND_POWER_DEEP_SLEEP
} nd_power_state_t;

typedef uint32_t nd_wakeup_reasons_t;

#define ND_WAKE_LPTIM       (1u << 0)
#define ND_WAKE_PULSE       (1u << 1)
#define ND_WAKE_IO          (1u << 2)
#define ND_WAKE_ESAM        (1u << 3)
#define ND_WAKE_NPU         (1u << 4)
#define ND_WAKE_IPC         (1u << 5)
#define ND_WAKE_BROWNOUT    (1u << 6)
#define ND_WAKE_CLOCK_FAULT (1u << 7)
#define ND_WAKE_AC_RESTORE  (1u << 8)

typedef uint32_t nd_power_active_t;

#define ND_ACTIVE_STORAGE (1u << 0)
#define ND_ACTIVE_ESAM    (1u << 1)
#define ND_ACTIVE_UART_TX (1u << 2)
#define ND_ACTIVE_NPU     (1u << 3)
#define ND_ACTIVE_IPC     (1u << 4)
#define ND_ACTIVE_UI      (1u << 5)
#define ND_ACTIVE_MASK_ALL 0x3Fu

typedef uint32_t nd_power_effects_t;

#define ND_POWER_EFFECT_GATE_NONESSENTIAL (1u << 0)
#define ND_POWER_EFFECT_COMMIT_DELTA      (1u << 1)
#define ND_POWER_EFFECT_ENTER_DEEP_SLEEP  (1u << 2)
#define ND_POWER_EFFECT_WAKE_FAST         (1u << 3)
#define ND_POWER_EFFECT_EMIT_CLOCK_FAULT  (1u << 4)
#define ND_POWER_EFFECT_REJECT_SLEEP      (1u << 5)

typedef enum {
    ND_POWER_EVENT_AC_LOST = 0,
    ND_POWER_EVENT_AC_RESTORED,
    ND_POWER_EVENT_BROWNOUT,
    ND_POWER_EVENT_LVD_CLEARED,
    ND_POWER_EVENT_WAKEUP,
    ND_POWER_EVENT_SLEEP_REQUEST,
    ND_POWER_EVENT_CLOCK_FAULT,
    ND_POWER_EVENT_JOB_STARTED,
    ND_POWER_EVENT_JOB_FINISHED,
    ND_POWER_EVENT_DELTA_COMMITTED
} nd_power_event_kind_t;

typedef struct {
    nd_power_event_kind_t kind;
    uint32_t value; /* wakeup reason bit or active bit; unused otherwise */
} nd_power_event_t;

#define ND_POWER_FSM_STORAGE_SIZE 32u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_POWER_FSM_STORAGE_SIZE];
} nd_power_fsm_storage_t;

typedef struct nd_power_fsm nd_power_fsm_t;

nd_power_fsm_t *nd_power_fsm_init(nd_power_fsm_storage_t *storage);
nd_power_state_t nd_power_fsm_state(const nd_power_fsm_t *fsm);
nd_power_active_t nd_power_fsm_mask(const nd_power_fsm_t *fsm);
nd_wakeup_reasons_t nd_power_fsm_wakeup_reasons(const nd_power_fsm_t *fsm);

/* Voting. Returns 0 on change, -1 for an unknown bit. */
int nd_power_fsm_hold(nd_power_fsm_t *fsm, nd_power_active_t bit);
int nd_power_fsm_release(nd_power_fsm_t *fsm, nd_power_active_t bit);
int nd_power_fsm_active(const nd_power_fsm_t *fsm, nd_power_active_t bit);

int nd_power_fsm_sleep_allowed(const nd_power_fsm_t *fsm, int rings_empty);

/* step(State, Event) -> Effects. `rings_empty` is the caller's snapshot of
 * all SPSC tiers; it is only consulted for a sleep request. */
nd_power_effects_t nd_power_fsm_dispatch(nd_power_fsm_t *fsm,
                                         const nd_power_event_t *event,
                                         int rings_empty);

#endif
