#ifndef ND_TARGET_STATEGRID_METERING_ENERGY_ADAPTER_H
#define ND_TARGET_STATEGRID_METERING_ENERGY_ADAPTER_H

#include <stdint.h>

#include "domain/metering/energy.h"

struct instance_t;
struct mbase_control_block_t;

/* Adds pulses, carries pending fractions, and mirrors the result back to the
 * legacy energy arrays. */
nd_energy_update_t metering_energy_add(struct instance_t *instance,
                                       nd_energy_direction_t direction,
                                       uint32_t pulses);

void metering_energy_clear(struct instance_t *instance);

void metering_energy_set_total(struct instance_t *instance,
                               nd_energy_direction_t direction,
                               uint32_t integer);

int64_t metering_energy_read(struct mbase_control_block_t *mbase_cb,
                             nd_energy_direction_t direction, uint8_t tariff,
                             nd_energy_resolution_t resolution);

int64_t metering_energy_read_combined(struct mbase_control_block_t *mbase_cb,
                                      uint8_t tariff,
                                      nd_energy_resolution_t resolution);

#endif
