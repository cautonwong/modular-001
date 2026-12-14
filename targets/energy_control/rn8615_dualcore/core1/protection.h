#ifndef ND_TARGET_RN8615_CORE1_PROTECTION_H
#define ND_TARGET_RN8615_CORE1_PROTECTION_H

#include <stdint.h>

#include "domains/metering/measurement_average.h"
#include "domains/telemetry/events/over_current.h"

#define PROTECTION_TRIPPED 1
#define PROTECTION_RECOVERED 2

/* Everything the hard-RT core owns lives in this composition-root instance.
 * There is no shared mutable domain object and no pointer crosses cores. */
typedef struct {
    nd_over_current_state_storage_t over_storage;
    nd_over_current_state_t *over;
    nd_measurement_average_storage_t average_storage;
    nd_measurement_average_t *average;
    int32_t average_ma;
    uint32_t threshold_ma;
    uint32_t seconds;
    uint8_t tripped;
} protection_t;

void protection_init(protection_t *protection, uint32_t threshold_ma);
void protection_set_threshold(protection_t *protection, uint32_t threshold_ma);
int32_t protection_average(const protection_t *protection);

/* One deterministic sample. Returns 0 or a mask of PROTECTION_TRIPPED /
 * PROTECTION_RECOVERED for the caller to report over the AMP ring. */
int protection_step(protection_t *protection, uint32_t tick,
                    int32_t current_ma);

#endif
