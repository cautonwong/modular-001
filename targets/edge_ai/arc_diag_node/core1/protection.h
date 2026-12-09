#ifndef ND_TARGET_ARC_DIAG_CORE1_PROTECTION_H
#define ND_TARGET_ARC_DIAG_CORE1_PROTECTION_H

#include <stdint.h>

#include "domains/metering/demand.h"
#include "domains/power_control/load_control/load_control.h"
#include "domains/telemetry/events/over_current.h"

#define PROTECTION_TRIPPED 1
#define PROTECTION_RECOVERED 2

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
    uint8_t tripped;
} protection_t;

void protection_init(protection_t *protection, uint32_t threshold_ma);
void protection_set_threshold(protection_t *protection, uint32_t threshold_ma);
uint32_t protection_demand(const protection_t *protection);

/* One deterministic sample. Returns 0 or a mask of PROTECTION_TRIPPED /
 * PROTECTION_RECOVERED for the caller to report over the mailbox. */
int protection_step(protection_t *protection, uint32_t tick,
                    int32_t current_ma);

#endif
