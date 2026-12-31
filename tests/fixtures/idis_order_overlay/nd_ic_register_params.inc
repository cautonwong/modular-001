/* Native C11 IDIS Pack3 table (nd_ic_register_params.inc); invariants locked by C tests. */
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "nd_idis_order_overlay_obis.h"
#define ND_IDIS_REG_PARAM_COUNT 9u

static const nd_reg_param_row_t nd_reg_param_rows[ND_IDIS_REG_PARAM_COUNT] = {
    {
        .ln = ND_OBIS_INIT(ND_OBIS_POWER_FAILURE_THRESHOLD),
        .kind = PARAM_POWER_THRESHOLD,
        .scaler = 0,
        .unit = 7u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_POWER),
        .reset_val = 0u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_MEASUREMENT_PERIOD_3),
        .kind = PARAM_MEASUREMENT_PERIOD,
        .scaler = 0,
        .unit = 7u,
        .flags = (ND_REG_PARAM_FLAG_RESETTABLE),
        .reset_val = 0u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_ORDER_CLOCK_SHIFT_LIMIT),
        .kind = PARAM_CLOCK_SHIFT,
        .scaler = 0,
        .unit = 7u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_CLOCK | ND_REG_PARAM_FLAG_MAX_3600),
        .reset_val = 60u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_PQ_SAG_THRESHOLD),
        .kind = PARAM_PQ_SAG,
        .scaler = -1,
        .unit = 35u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_65535),
        .reset_val = 0u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_PQ_SWELL_THRESHOLD),
        .kind = PARAM_PQ_SWELL,
        .scaler = -1,
        .unit = 35u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_65535),
        .reset_val = 0u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_PQ_CUT_THRESHOLD),
        .kind = PARAM_PQ_CUT,
        .scaler = -1,
        .unit = 35u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_65535),
        .reset_val = 0u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_PQ_SAG_TIME),
        .kind = PARAM_PQ_SAG_TIME,
        .scaler = 0,
        .unit = 7u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_3600),
        .reset_val = 0u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_PQ_SWELL_TIME),
        .kind = PARAM_PQ_SWELL_TIME,
        .scaler = 1,
        .unit = 8u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_3600),
        .reset_val = 17u,
    },
    {
        .ln = ND_OBIS_INIT(ND_OBIS_PQ_CUT_TIME),
        .kind = PARAM_PQ_CUT_TIME,
        .scaler = 0,
        .unit = 7u,
        .flags = (ND_REG_PARAM_FLAG_WRITABLE | ND_REG_PARAM_FLAG_RESETTABLE | ND_REG_PARAM_FLAG_NEEDS_PQ | ND_REG_PARAM_FLAG_MAX_3600),
        .reset_val = 0u,
    },
};
