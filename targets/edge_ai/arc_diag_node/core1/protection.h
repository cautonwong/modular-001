#ifndef ND_TARGET_ARC_DIAG_CORE1_PROTECTION_H
#define ND_TARGET_ARC_DIAG_CORE1_PROTECTION_H

#include <stdint.h>

#include "domains/metering/demand.h"
#include "domains/power_control/load_control/load_control.h"
#include "domains/telemetry/events/over_current.h"

#define PROTECTION_TRIPPED 1
#define PROTECTION_RECOVERED 2
#define PROTECTION_ESTOP 4
#define PROTECTION_LOCKOUT 8

/* Five static actuation priorities. Emergency stop is highest and preempts
 * any in-flight lower-priority command. */
#define ND_ACT_PRIORITY_LEVELS 5u

typedef enum {
    ND_ACT_REFUSAL_NONE = 0,
    ND_ACT_REFUSAL_UNKNOWN = 1,
    ND_ACT_REFUSAL_LOCKOUT = 2,
    ND_ACT_REFUSAL_PRIORITY = 3,
    ND_ACT_REFUSAL_LEASE = 4,
    ND_ACT_REFUSAL_LEASE_EXPIRED = 5
} nd_act_refusal_t;

typedef enum {
    ND_ACT_PRIO_LOW = 0,
    ND_ACT_PRIO_NORMAL = 1,
    ND_ACT_PRIO_HIGH = 2,
    ND_ACT_PRIO_CRITICAL = 3,
    ND_ACT_PRIO_EMERGENCY = 4
} nd_act_priority_t;

typedef enum {
    ND_ACT_CMD_NONE = 0,
    ND_ACT_CMD_DERATE = 1,
    ND_ACT_CMD_LOAD_ON = 2,
    ND_ACT_CMD_LOAD_OFF = 3,
    ND_ACT_CMD_TRIP_RESET = 4,
    ND_ACT_CMD_EMERGENCY_STOP = 5
} nd_act_command_t;

typedef struct {
    uint32_t owner;
    uint32_t expires_tick;
    uint32_t ttl_ticks;
    uint8_t active;
} nd_act_lease_t;

/* Everything the hard-RT core owns lives in this caller-provided instance.
 * There is no shared mutable domain object and no pointer crosses cores. */
typedef struct {
    load_control_storage_t load_storage;
    load_control_state_t *load;
    nd_over_current_state_storage_t over_storage;
    nd_over_current_state_t *over;
    nd_demand_storage_t demand_storage;
    nd_demand_config_t demand_config;
    uint32_t demand_slide[1];
    nd_demand_t *demand;
    uint32_t threshold_ma;
    uint32_t seconds;
    nd_act_lease_t lease;
    uint32_t active_until;
    nd_act_refusal_t refusal;
    uint8_t lockout;
    uint8_t hw_trip;
    uint8_t estop;
    uint8_t active_cmd;
    uint8_t active_priority;
    uint8_t tripped;
} protection_t;

void protection_init(protection_t *protection, uint32_t threshold_ma);
void protection_set_threshold(protection_t *protection, uint32_t threshold_ma);

/* Dead-man lease for actuation commands: ttl_ticks must be re-armed or
 * renewed before expires_tick, or the active command trips to LOCKOUT. */
int nd_act_lease_arm(nd_act_lease_t *lease, uint32_t owner, uint32_t ttl_ticks,
                     uint32_t now_tick);
int nd_act_lease_renew(nd_act_lease_t *lease, uint32_t owner,
                       uint32_t now_tick);
int nd_act_lease_valid(const nd_act_lease_t *lease, uint32_t now_tick);

/* Static-whitelist actuator command. A hardware trip latches LOCKOUT and
 * refuses reclose commands until an explicit leased TRIP_RESET. A higher
 * priority command, including emergency stop, preempts an in-flight lower
 * priority command. */
nd_act_refusal_t protection_command(protection_t *protection, uint8_t command,
                                    const nd_act_lease_t *lease, uint32_t tick);
uint8_t protection_locked_out(const protection_t *protection);
uint8_t protection_tripped(const protection_t *protection);
uint8_t protection_estop_active(const protection_t *protection);
uint8_t protection_active_command(const protection_t *protection);
nd_act_refusal_t protection_last_refusal(const protection_t *protection);
uint32_t protection_demand(const protection_t *protection);

/* One deterministic sample. Returns 0 or a mask of PROTECTION_TRIPPED /
 * PROTECTION_RECOVERED for the caller to report over the mailbox. */
int protection_step(protection_t *protection, uint32_t tick,
                    int32_t current_ma);

#endif
