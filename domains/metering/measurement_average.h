#ifndef ND_DOMAIN_METERING_MEASUREMENT_AVERAGE_H
#define ND_DOMAIN_METERING_MEASUREMENT_AVERAGE_H

#include <stdint.h>

#include "domains/metering/measurement.h"

/*
 * Fixed-point averaging for IDIS instantaneous/average values and PQ profile
 * captures. The caller supplies already-scaled samples; the accumulator keeps
 * the sample scaler/unit so the result is directly usable.
 */
typedef struct nd_measurement_average nd_measurement_average_t;

/* RISC-V ILP32 aligns 64-bit types to 8 bytes and enums to 4, so its
 * opaque storage follows the wide-ABI sizing branch. */
#if UINTPTR_MAX > 0xFFFFFFFFu || (defined(__riscv) && __riscv_xlen == 32)
#define ND_MEASUREMENT_AVERAGE_STORAGE_BYTES 24u
#else
#define ND_MEASUREMENT_AVERAGE_STORAGE_BYTES 16u
#endif
typedef union {
    uint8_t bytes[ND_MEASUREMENT_AVERAGE_STORAGE_BYTES];
    uint64_t align;
} nd_measurement_average_storage_t;

static inline nd_measurement_average_t *
nd_measurement_average_of(nd_measurement_average_storage_t *storage)
{
    return (nd_measurement_average_t *)(void *)storage;
}

static inline const nd_measurement_average_t *
nd_measurement_average_of_const(const nd_measurement_average_storage_t *storage)
{
    return (const nd_measurement_average_t *)(const void *)storage;
}

nd_measurement_average_t *nd_measurement_average_init(
    nd_measurement_average_storage_t *storage);
int nd_measurement_average_add(nd_measurement_average_t *average,
                               const nd_measurement_value_t *value);
int nd_measurement_average_value(const nd_measurement_average_t *average,
                                 nd_measurement_value_t *out);
int nd_measurement_average_reset(nd_measurement_average_t *average);

#endif
