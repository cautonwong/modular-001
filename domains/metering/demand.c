#include "domains/metering/demand.h"
#include "domains/common/calendar.h"

#include <string.h>

struct nd_demand {
    nd_demand_config_t config;
    uint64_t cumulative_seconds;
    uint32_t cumulative_minute;
    uint32_t seconds;
    uint32_t value;
    uint32_t fee_value;
    /* Exact floor(minute sum / sliding) as quotient plus remainder: the sum
     * of 255 minute averages overflows uint32 while the quotient does not,
     * and this keeps the storage at 48 bytes without a 64-bit divide. */
    uint8_t cumulative_remainder;
    uint8_t minute_count;
    uint8_t slide_index;
    uint8_t slide_count;
    uint8_t fee_count;
};

_Static_assert(sizeof(struct nd_demand) <= ND_DEMAND_STORAGE_BYTES,
               "nd_demand_storage_t is too small");
_Static_assert(_Alignof(struct nd_demand) <= _Alignof(nd_demand_storage_t),
               "nd_demand_storage_t is under-aligned");

static uint32_t magnitude(int32_t value)
{
    return value < 0 ? (uint32_t)(-(value + 1)) + 1u : (uint32_t)value;
}

nd_demand_t *nd_demand_init(nd_demand_storage_t *storage,
                            const nd_demand_config_t *config)
{
    if (storage == NULL || config == NULL || config->slide == NULL) {
        return NULL;
    }
    if (config->max_slide == 0 || config->sliding == 0) {
        return NULL;
    }
    if (config->slide_num == 0 || config->slide_num > config->max_slide) {
        return NULL;
    }

    memset(storage, 0, sizeof(*storage));
    memset(config->slide, 0,
           (size_t)config->max_slide * sizeof(config->slide[0]));
    nd_demand_t *demand = nd_demand_of(storage);
    demand->config = *config;
    return demand;
}

void nd_demand_on_second(nd_demand_t *demand, int32_t power)
{
    demand->cumulative_seconds += magnitude(power);
    demand->seconds++;
}

static uint32_t recent_average(const nd_demand_t *demand, uint8_t count)
{
    /* The sum of max_slide 32-bit slides overflows uint32 for MW-scale
     * values; count never exceeds slide_num, so the quotient fits again. */
    uint64_t sum = 0;
    uint8_t index = demand->slide_index;

    for (uint8_t taken = 0; taken < count; taken++) {
        index = index == 0 ? (uint8_t)(demand->config.max_slide - 1)
                           : (uint8_t)(index - 1);
        sum += demand->config.slide[index];
    }
    return (uint32_t)ND_DIV_U64_U32(sum, demand->config.slide_num);
}

nd_demand_update_t nd_demand_on_minute(nd_demand_t *demand)
{
    if (demand->seconds != 0) {
        uint32_t minute = (uint32_t)ND_DIV_U64_U32(
            demand->cumulative_seconds, demand->seconds);
        uint32_t remainder = demand->cumulative_remainder
                             + minute % demand->config.sliding;
        demand->cumulative_minute += minute / demand->config.sliding;
        if (remainder >= demand->config.sliding) {
            remainder -= demand->config.sliding;
            demand->cumulative_minute++;
        }
        demand->cumulative_remainder = (uint8_t)remainder;
        demand->cumulative_seconds = 0;
        demand->seconds = 0;
    }

    demand->minute_count++;
    if (demand->minute_count < demand->config.sliding) {
        return ND_DEMAND_NONE;
    }

    demand->config.slide[demand->slide_index] = demand->cumulative_minute;
    demand->minute_count = 0;
    demand->cumulative_minute = 0;
    demand->cumulative_remainder = 0;
    demand->slide_index++;
    if (demand->slide_index >= demand->config.max_slide) {
        demand->slide_index = 0;
    }

    if (demand->slide_count < demand->config.slide_num) {
        demand->slide_count++;
    }
    if (demand->fee_count < demand->config.slide_num) {
        demand->fee_count++;
    }

    nd_demand_update_t update = ND_DEMAND_BOTH;
    if (demand->config.mode == 1) {
        update = ND_DEMAND_NONE;
        if (demand->slide_count == demand->config.slide_num
            && demand->fee_count == demand->config.slide_num) {
            update = ND_DEMAND_BOTH;
        } else if (demand->slide_count == demand->config.slide_num) {
            update = ND_DEMAND_VALUE;
        } else if (demand->fee_count == demand->config.slide_num) {
            update = ND_DEMAND_FEE;
        }
    }

    if (update == ND_DEMAND_BOTH || update == ND_DEMAND_VALUE) {
        demand->value = recent_average(demand, demand->slide_count);
    }
    if (update == ND_DEMAND_BOTH || update == ND_DEMAND_FEE) {
        demand->fee_value = recent_average(demand, demand->fee_count);
    }
    return update;
}

uint32_t nd_demand_value(const nd_demand_t *demand)
{
    return demand->value;
}

uint32_t nd_demand_fee_value(const nd_demand_t *demand)
{
    return demand->fee_value;
}

int nd_demand_snapshot(const nd_demand_t *demand, nd_demand_snapshot_t *out)
{
    if (demand == NULL || out == NULL) {
        return -1;
    }
    out->current_value = demand->value;
    out->current_fee_value = demand->fee_value;
    out->period_seconds = (uint32_t)demand->config.sliding * 60u;
    out->periods = demand->config.slide_num;
    return 0;
}

int nd_demand_reset(nd_demand_t *demand)
{
    if (demand == NULL) {
        return -1;
    }
    demand->cumulative_seconds = 0;
    demand->cumulative_minute = 0;
    demand->cumulative_remainder = 0;
    demand->seconds = 0;
    demand->value = 0;
    demand->fee_value = 0;
    demand->minute_count = 0;
    demand->slide_index = 0;
    demand->slide_count = 0;
    demand->fee_count = 0;
    memset(demand->config.slide, 0,
           (size_t)demand->config.max_slide * sizeof(demand->config.slide[0]));
    return 0;
}

int nd_demand_next_period(nd_demand_t *demand)
{
    if (demand == NULL) {
        return -1;
    }
    return (int)nd_demand_on_minute(demand);
}
