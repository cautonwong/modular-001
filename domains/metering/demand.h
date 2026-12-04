#ifndef ND_DOMAIN_METERING_DEMAND_H
#define ND_DOMAIN_METERING_DEMAND_H

#include <stdint.h>

/*
 * Sliding-window demand register. One instance owns one demand object.
 *
 * mode 0 updates demand and fee demand at every slide period.
 * mode 1 updates them only when the full demand period has elapsed.
 *
 * The sliding-window backing array is caller-owned storage: config.slide must
 * point at max_slide uint32_t entries that outlive the demand.
 */
typedef struct {
    uint32_t max_slide;
    uint8_t sliding;
    uint8_t slide_num;
    uint8_t mode;
    uint32_t *slide;
} nd_demand_config_t;

typedef struct nd_demand nd_demand_t;

#define ND_DEMAND_STORAGE_BYTES 48u
typedef union {
    uint8_t bytes[ND_DEMAND_STORAGE_BYTES];
    uint64_t align;
} nd_demand_storage_t;

static inline nd_demand_t *nd_demand_of(nd_demand_storage_t *storage)
{
    return (nd_demand_t *)(void *)storage;
}

static inline const nd_demand_t *
nd_demand_of_const(const nd_demand_storage_t *storage)
{
    return (const nd_demand_t *)(const void *)storage;
}

typedef enum {
    ND_DEMAND_NONE = 0,
    ND_DEMAND_BOTH = 1,
    ND_DEMAND_VALUE = 2,
    ND_DEMAND_FEE = 3
} nd_demand_update_t;

nd_demand_t *nd_demand_init(nd_demand_storage_t *storage,
                            const nd_demand_config_t *config);

void nd_demand_on_second(nd_demand_t *demand, int32_t power);

nd_demand_update_t nd_demand_on_minute(nd_demand_t *demand);

uint32_t nd_demand_value(const nd_demand_t *demand);

uint32_t nd_demand_fee_value(const nd_demand_t *demand);

typedef struct {
    uint32_t current_value;
    uint32_t current_fee_value;
    uint32_t period_seconds;
    uint16_t periods;
} nd_demand_snapshot_t;

int nd_demand_snapshot(const nd_demand_t *demand, nd_demand_snapshot_t *out);

int nd_demand_reset(nd_demand_t *demand);

int nd_demand_next_period(nd_demand_t *demand);

#endif
