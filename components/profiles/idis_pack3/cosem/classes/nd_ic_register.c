#include "components/profiles/idis_pack3/cosem/classes/nd_ic_register.h"

#include <string.h>

#include "components/profiles/idis_pack3/mapper_idis/nd_idis_energy.h"

/* Parameter registers backed by target configuration. */
typedef enum {
    PARAM_NONE = 0,
    PARAM_CLOCK_SHIFT,
    PARAM_PQ_SAG,
    PARAM_PQ_SWELL,
    PARAM_PQ_CUT,
    PARAM_PQ_SAG_TIME,
    PARAM_PQ_SWELL_TIME,
    PARAM_PQ_CUT_TIME,
    PARAM_POWER_DURATION,
    PARAM_POWER_THRESHOLD,
    PARAM_MEASUREMENT_PERIOD
} param_kind_t;

#define ND_REG_PARAM_FLAG_WRITABLE 0x01u
#define ND_REG_PARAM_FLAG_RESETTABLE 0x02u
#define ND_REG_PARAM_FLAG_NEEDS_CLOCK 0x04u
#define ND_REG_PARAM_FLAG_NEEDS_PQ 0x08u
#define ND_REG_PARAM_FLAG_NEEDS_POWER 0x10u
#define ND_REG_PARAM_FLAG_MAX_3600 0x20u
#define ND_REG_PARAM_FLAG_MAX_65535 0x40u

typedef struct {
    nd_obis_t ln;          /* 6 B: canonical logical name */
    uint8_t kind;          /* 1 B: param_kind_t */
    int8_t scaler;         /* 1 B: DLMS scaler */
    uint8_t unit;          /* 1 B: DLMS unit enum */
    uint8_t flags;         /* 1 B: access / dependency / limit flags */
    uint16_t reset_val;    /* 2 B: reset default value */
} nd_reg_param_row_t;      /* 12 B: compact sorted instance table */

_Static_assert(sizeof(nd_reg_param_row_t) == 12u,
               "register parameter row must stay 12 bytes");

typedef enum {
    ND_REG_FAMILY_PQ_STAT = 1,
    ND_REG_FAMILY_AVERAGE = 2,
    ND_REG_FAMILY_MEASUREMENT = 3,
} nd_reg_obj_family_t;

typedef enum {
    ND_PQ_STAT_SAG_COUNT = 0,
    ND_PQ_STAT_SAG_DURATION = 1,
    ND_PQ_STAT_SAG_MAGNITUDE = 2,
    ND_PQ_STAT_SWELL_COUNT = 3,
    ND_PQ_STAT_SWELL_DURATION = 4,
    ND_PQ_STAT_SWELL_MAGNITUDE = 5,
} nd_pq_stat_kind_t;

#define ND_REG_OBJ_FLAG_HAS_UNIT 0x01u

typedef struct {
    nd_obis_t ln;      /* 6 B: canonical logical name */
    uint8_t family;    /* 1 B: nd_reg_obj_family_t */
    uint8_t sub_id;    /* 1 B: kind / average channel / measure quantity */
    uint8_t phase;     /* 1 B: 1..3 (PQ_STAT, AVERAGE); 0..3 (MEASUREMENT) */
    int8_t scaler;     /* 1 B: PQ_STAT scaler */
    uint8_t unit;      /* 1 B: PQ_STAT unit */
    uint8_t flags;     /* 1 B: ND_REG_OBJ_FLAG_HAS_UNIT */
} nd_reg_obj_row_t;

_Static_assert(sizeof(nd_reg_obj_row_t) == 12u,
               "register object row must stay 12 bytes");

#include "nd_ic_register_params.inc"
#include "nd_ic_register_objects.inc"

_Static_assert(ND_IDIS_REG_PARAM_COUNT <= 255u,
               "register parameter binary-search index must fit uint8_t");
_Static_assert(ND_IDIS_REG_OBJ_COUNT <= 255u,
               "register object binary-search index must fit uint8_t");

static const nd_reg_obj_row_t *find_reg_obj_row(const nd_obis_t *ln)
{
    uint8_t low = 0u;
    uint8_t high = (uint8_t)ND_IDIS_REG_OBJ_COUNT;

    if (ln == NULL) {
        return NULL;
    }
    while (low < high) {
        uint8_t middle = (uint8_t)(low + (high - low) / 2u);
        int order = memcmp(ln, &nd_reg_obj_rows[middle].ln,
                           sizeof(nd_obis_t));
        if (order == 0) {
            return &nd_reg_obj_rows[middle];
        }
        if (order < 0) {
            high = middle;
        } else {
            low = (uint8_t)(middle + 1u);
        }
    }
    return NULL;
}

static const nd_reg_param_row_t *find_param_row(const nd_obis_t *ln)
{
    uint8_t low = 0u;
    uint8_t high = (uint8_t)ND_IDIS_REG_PARAM_COUNT;

    if (ln == NULL) {
        return NULL;
    }
    while (low < high) {
        uint8_t middle = (uint8_t)(low + (high - low) / 2u);
        int order = memcmp(ln, &nd_reg_param_rows[middle].ln,
                           sizeof(nd_obis_t));
        if (order == 0) {
            return &nd_reg_param_rows[middle];
        }
        if (order < 0) {
            high = middle;
        } else {
            low = (uint8_t)(middle + 1u);
        }
    }
    return NULL;
}

static int read_unsigned_value(nd_axdr_reader_t *in, uint32_t *value)
{
    uint8_t tag = nd_axdr_get_tag(in);
    if (tag == ND_AXDR_UNSIGNED) {
        *value = nd_axdr_get_u8(in);
    } else if (tag == ND_AXDR_LONG_UNSIGNED) {
        *value = nd_axdr_get_u16(in);
    } else if (tag == ND_AXDR_DOUBLE_LONG_UNSIGNED) {
        *value = nd_axdr_get_u32(in);
    } else {
        return -1;
    }
    return nd_axdr_reader_ok(in) ? 0 : -1;
}

static int32_t time_value(uint16_t specific, uint16_t fallback)
{
    return specific != 0 ? specific : fallback;
}

static int32_t param_value(const nd_idis_register_state_t *state,
                           param_kind_t kind)
{
    nd_pq_config_t pq = nd_pq_config_get(state->pq);
    int has_pq = state->pq != NULL;
    nd_power_failure_state_view_t power = {0};
    int has_power = state->power != NULL;
    if (has_power) {
        nd_power_failure_state_get(state->power, &power);
    }
    switch (kind) {
    case PARAM_CLOCK_SHIFT:
        return state->clock != NULL ? state->clock->time_shift_limit : 0;
    case PARAM_PQ_SAG:
        return has_pq ? pq.voltage_sag : 0;
    case PARAM_PQ_SWELL:
        return has_pq ? pq.voltage_swell : 0;
    case PARAM_PQ_CUT:
        return has_pq ? pq.voltage_cut : 0;
    case PARAM_PQ_SAG_TIME:
        return state->pq != NULL
                   ? time_value(pq.sag_debounce_seconds,
                                pq.debounce_seconds)
                   : 0;
    case PARAM_PQ_SWELL_TIME:
        return state->pq != NULL
                   ? time_value(pq.swell_debounce_seconds,
                                pq.debounce_seconds)
                   : 0;
    case PARAM_PQ_CUT_TIME:
        return state->pq != NULL
                   ? time_value(pq.cut_debounce_seconds,
                                pq.debounce_seconds)
                   : 0;
    case PARAM_POWER_DURATION:
        return has_power ? (int32_t)power.last_duration : 0;
    case PARAM_POWER_THRESHOLD:
        return has_power ? power.threshold_seconds : 0;
    case PARAM_MEASUREMENT_PERIOD:
        return (int32_t)state->measurement_period_3;
    default:
        return 0;
    }
}

static int param_reset(nd_idis_register_state_t *state,
                       const nd_reg_param_row_t *row)
{
    if ((row->flags & ND_REG_PARAM_FLAG_RESETTABLE) == 0u) {
        return ND_ERR_ACCESS_DENIED;
    }
    nd_pq_config_t pq = nd_pq_config_get(state->pq);
    nd_power_failure_state_view_t power = {0};
    if (state->power != NULL) {
        nd_power_failure_state_get(state->power, &power);
    }
    switch ((param_kind_t)row->kind) {
    case PARAM_CLOCK_SHIFT:
        if (state->clock == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        state->clock->time_shift_limit = row->reset_val;
        if (state->pq != NULL) {
            nd_pq_config_set(state->pq, &pq);
        }
        if (state->power != NULL) {
            nd_power_failure_state_set(state->power, &power);
        }
        return ND_OK;
    case PARAM_PQ_SAG:
    case PARAM_PQ_SWELL:
    case PARAM_PQ_CUT:
    case PARAM_PQ_SAG_TIME:
    case PARAM_PQ_SWELL_TIME:
    case PARAM_PQ_CUT_TIME:
        if (state->pq == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        if (row->kind == PARAM_PQ_SAG) {
            pq.voltage_sag = (int32_t)row->reset_val;
        } else if (row->kind == PARAM_PQ_SWELL) {
            pq.voltage_swell = (int32_t)row->reset_val;
        } else if (row->kind == PARAM_PQ_CUT) {
            pq.voltage_cut = (int32_t)row->reset_val;
        } else if (row->kind == PARAM_PQ_SAG_TIME) {
            pq.sag_debounce_seconds = row->reset_val;
        } else if (row->kind == PARAM_PQ_SWELL_TIME) {
            pq.swell_debounce_seconds = row->reset_val;
        } else {
            pq.cut_debounce_seconds = row->reset_val;
        }
        if (state->pq != NULL) {
            nd_pq_config_set(state->pq, &pq);
        }
        if (state->power != NULL) {
            nd_power_failure_state_set(state->power, &power);
        }
        return ND_OK;
    case PARAM_POWER_DURATION:
        if (state->power == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        power.last_duration = row->reset_val;
        if (state->pq != NULL) {
            nd_pq_config_set(state->pq, &pq);
        }
        if (state->power != NULL) {
            nd_power_failure_state_set(state->power, &power);
        }
        return ND_OK;
    case PARAM_POWER_THRESHOLD:
        if (state->power == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        power.threshold_seconds = row->reset_val;
        if (state->pq != NULL) {
            nd_pq_config_set(state->pq, &pq);
        }
        if (state->power != NULL) {
            nd_power_failure_state_set(state->power, &power);
        }
        return ND_OK;
    case PARAM_MEASUREMENT_PERIOD:
        state->measurement_period_3 = row->reset_val;
        if (state->pq != NULL) {
            nd_pq_config_set(state->pq, &pq);
        }
        if (state->power != NULL) {
            nd_power_failure_state_set(state->power, &power);
        }
        return ND_OK;
    default:
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
}

static int put_logical_name(nd_axdr_writer_t *out, const nd_obis_t *ln)
{
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, 6);
    nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
    return nd_axdr_writer_ok(out) ? ND_OK : ND_ERR_OPERATION_NOT_POSSIBLE;
}

static int get_param(nd_idis_register_state_t *state,
                     const nd_reg_param_row_t *row,
                     uint8_t attribute_id, nd_axdr_writer_t *out)
{
    uint8_t flags = row->flags;
    if (((flags & ND_REG_PARAM_FLAG_NEEDS_CLOCK) != 0u
         && state->clock == NULL)
        || ((flags & ND_REG_PARAM_FLAG_NEEDS_POWER) != 0u
            && state->power == NULL)
        || ((flags & ND_REG_PARAM_FLAG_NEEDS_PQ) != 0u
            && state->pq == NULL)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    int32_t value = param_value(state, (param_kind_t)row->kind);
    if (attribute_id == 2) {
        nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
        nd_axdr_put_u16(out, (uint16_t)value);
    } else if (attribute_id == 3) {
        nd_axdr_put_structure_header(out, 2);
        nd_axdr_put_tag(out, ND_AXDR_INTEGER);
        nd_axdr_put_u8(out, (uint8_t)row->scaler);
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, row->unit);
    } else {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK : ND_ERR_OPERATION_NOT_POSSIBLE;
}

static uint8_t wire_unit(nd_measurement_unit_t unit)
{
    switch (unit) {
    case ND_MEASUREMENT_UNIT_VOLT:
        return 35;
    case ND_MEASUREMENT_UNIT_AMPERE:
        return 33;
    case ND_MEASUREMENT_UNIT_WATT:
        return 27;
    case ND_MEASUREMENT_UNIT_VAR:
        return 29;
    case ND_MEASUREMENT_UNIT_VA:
        return 28;
    case ND_MEASUREMENT_UNIT_HERTZ:
        return 44;
    default:
        return 0xFF;
    }
}

static int get_pq_stat(const nd_idis_register_state_t *state,
                       const nd_reg_obj_row_t *row,
                       uint8_t attribute_id, nd_axdr_writer_t *out)
{
    if (state->pq == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (state->phases != 0u && row->phase > state->phases) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 1u) {
        return put_logical_name(out, &row->ln);
    }
    nd_pq_state_view_t view;
    nd_pq_state_get(state->pq, &view);
    uint8_t index = (uint8_t)(row->phase - 1u);
    int32_t value = 0;
    switch ((nd_pq_stat_kind_t)row->sub_id) {
    case ND_PQ_STAT_SAG_COUNT:
        value = view.sag_phase_count[index];
        break;
    case ND_PQ_STAT_SAG_DURATION:
        value = (int32_t)view.sag_phase_duration[index];
        break;
    case ND_PQ_STAT_SAG_MAGNITUDE:
        value = view.sag_phase_magnitude[index];
        break;
    case ND_PQ_STAT_SWELL_COUNT:
        value = view.swell_phase_count[index];
        break;
    case ND_PQ_STAT_SWELL_DURATION:
        value = (int32_t)view.swell_phase_duration[index];
        break;
    case ND_PQ_STAT_SWELL_MAGNITUDE:
        value = view.swell_phase_magnitude[index];
        break;
    default:
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 2u) {
        nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
        nd_axdr_put_u16(out, (uint16_t)value);
    } else if (attribute_id == 3u
               && (row->flags & ND_REG_OBJ_FLAG_HAS_UNIT) != 0u) {
        nd_axdr_put_structure_header(out, 2);
        nd_axdr_put_tag(out, ND_AXDR_INTEGER);
        nd_axdr_put_u8(out, (uint8_t)row->scaler);
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, row->unit);
    } else {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK : ND_ERR_OPERATION_NOT_POSSIBLE;
}

static int get_average(const nd_idis_register_state_t *state,
                       const nd_reg_obj_row_t *row,
                       uint8_t attribute_id, nd_axdr_writer_t *out)
{
    if (state->phases != 0u && row->phase > state->phases) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 1u) {
        return put_logical_name(out, &row->ln);
    }
    if (state->average == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    nd_measurement_value_t value;
    if (nd_idis_average_get(state->average, row->sub_id, &value) != 0) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    if (attribute_id == 2u) {
        nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
        nd_axdr_put_u32(out, (uint32_t)value.value);
    } else if (attribute_id == 3u) {
        nd_axdr_put_structure_header(out, 2);
        nd_axdr_put_tag(out, ND_AXDR_INTEGER);
        nd_axdr_put_u8(out, (uint8_t)value.scaler);
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, wire_unit(value.unit));
    } else {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK : ND_ERR_OPERATION_NOT_POSSIBLE;
}

static int get_measurement(const nd_idis_register_state_t *state,
                           const nd_reg_obj_row_t *row,
                           uint8_t attribute_id, nd_axdr_writer_t *out)
{
    if (state->measurement == NULL || state->measurement->read == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (state->phases != 0u && row->phase > state->phases) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 1u) {
        return put_logical_name(out, &row->ln);
    }
    nd_measurement_value_t value;
    if (state->measurement->read(state->measurement->ctx,
                                 (nd_measure_quantity_t)row->sub_id,
                                 row->phase, &value) != 0) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    switch (attribute_id) {
    case 2:
        nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
        nd_axdr_put_u32(out, (uint32_t)value.value);
        break;
    case 3:
        nd_axdr_put_structure_header(out, 2);
        nd_axdr_put_tag(out, ND_AXDR_INTEGER);
        nd_axdr_put_u8(out, (uint8_t)value.scaler);
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, wire_unit(value.unit));
        break;
    case 4:
        nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
        nd_axdr_put_u8(out, value.status);
        break;
    case 5: {
        uint8_t time[12] = {0};
        nd_dlms_datetime_t now;
        if (state->clock != NULL && state->clock->port != NULL
            && state->clock->port->read != NULL
            && state->clock->port->read(state->clock->port->ctx, &now) == 0) {
            time[0] = (uint8_t)(now.year >> 8);
            time[1] = (uint8_t)now.year;
            time[2] = now.month;
            time[3] = now.day;
            time[5] = now.hour;
            time[6] = now.minute;
            time[7] = now.second;
        }
        nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
        nd_axdr_put_length(out, sizeof(time));
        nd_axdr_put_octets(out, time, sizeof(time));
        break;
    }
    default:
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK : ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_pq_stat_matches(const nd_obis_t *ln)
{
    const nd_reg_obj_row_t *row = find_reg_obj_row(ln);
    return row != NULL && row->family == ND_REG_FAMILY_PQ_STAT;
}

int nd_ic_register_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id,
                       const nd_axdr_reader_t *selector,
                       nd_axdr_writer_t *out)
{
    nd_idis_register_state_t *state = ctx;
    (void)client_sap;
    (void)selector;
    if (state == NULL || ln == NULL || out == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    const nd_reg_param_row_t *param = find_param_row(ln);
    if (param != NULL) {
        if (attribute_id == 1) {
            return put_logical_name(out, ln);
        }
        return get_param(state, param, attribute_id, out);
    }
    const nd_reg_obj_row_t *row = find_reg_obj_row(ln);
    if (row != NULL) {
        switch ((nd_reg_obj_family_t)row->family) {
        case ND_REG_FAMILY_PQ_STAT:
            return get_pq_stat(state, row, attribute_id, out);
        case ND_REG_FAMILY_AVERAGE:
            return get_average(state, row, attribute_id, out);
        case ND_REG_FAMILY_MEASUREMENT:
            return get_measurement(state, row, attribute_id, out);
        default:
            return ND_ERR_OBJECT_UNDEFINED;
        }
    }
    nd_idis_energy_map_t map;
    if (nd_idis_energy_map(ln, &map) == 0) {
        if (attribute_id == 1) {
            return put_logical_name(out, ln);
        }
        if (state->energy == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        int64_t value = nd_energy_set_read_raw(state->energy, map.first,
                                               map.tariff);
        if (map.combine != 0) {
            int64_t second = nd_energy_set_read_raw(state->energy, map.second,
                                                    map.tariff);
            value += map.combine * second;
        }
        if (map.divisor != 0) {
            value /= map.divisor;
        }
        if (attribute_id == 2) {
            if (map.signed_value) {
                nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG);
                nd_axdr_put_u32(out, (uint32_t)(int32_t)value);
            } else {
                nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
                nd_axdr_put_u32(out, (uint32_t)value);
            }
        } else if (attribute_id == 3) {
            nd_axdr_put_structure_header(out, 2);
            nd_axdr_put_tag(out, ND_AXDR_INTEGER);
            nd_axdr_put_u8(out, 0);
            nd_axdr_put_tag(out, ND_AXDR_ENUM);
            nd_axdr_put_u8(out, map.unit);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        return nd_axdr_writer_ok(out) ? ND_OK
                                      : ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    return ND_ERR_OBJECT_UNDEFINED;
}

int nd_ic_register_set(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id, nd_axdr_reader_t *in)
{
    nd_idis_register_state_t *state = ctx;
    (void)client_sap;
    if (state == NULL || ln == NULL || in == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    nd_pq_config_t pq = nd_pq_config_get(state->pq);
    nd_power_failure_state_view_t power = {0};
    if (state->power != NULL) {
        nd_power_failure_state_get(state->power, &power);
    }
    const nd_reg_param_row_t *row = find_param_row(ln);
    if (row == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id != 2) {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    uint32_t value;
    if (read_unsigned_value(in, &value) != 0) {
        return ND_ERR_TYPE_MISMATCH;
    }
    uint8_t flags = row->flags;
    if ((flags & ND_REG_PARAM_FLAG_WRITABLE) == 0u) {
        return ND_ERR_ACCESS_DENIED;
    }
    if ((flags & ND_REG_PARAM_FLAG_NEEDS_CLOCK) != 0u
        && state->clock == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if ((flags & ND_REG_PARAM_FLAG_NEEDS_POWER) != 0u
        && state->power == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if ((flags & ND_REG_PARAM_FLAG_NEEDS_PQ) != 0u && state->pq == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if ((flags & ND_REG_PARAM_FLAG_MAX_3600) != 0u && value > 3600u) {
        return ND_ERR_TYPE_MISMATCH;
    }
    if ((flags & ND_REG_PARAM_FLAG_MAX_65535) != 0u && value > 65535u) {
        return ND_ERR_TYPE_MISMATCH;
    }
    switch ((param_kind_t)row->kind) {
    case PARAM_MEASUREMENT_PERIOD:
        state->measurement_period_3 = value;
        return ND_OK;
    case PARAM_CLOCK_SHIFT:
        state->clock->time_shift_limit = (uint16_t)value;
        return ND_OK;
    case PARAM_POWER_THRESHOLD:
        power.threshold_seconds = (uint16_t)value;
        nd_power_failure_state_set(state->power, &power);
        return ND_OK;
    case PARAM_POWER_DURATION:
        power.last_duration = value;
        nd_power_failure_state_set(state->power, &power);
        return ND_OK;
    case PARAM_PQ_SAG:
        pq.voltage_sag = (int32_t)value;
        break;
    case PARAM_PQ_SWELL:
        pq.voltage_swell = (int32_t)value;
        break;
    case PARAM_PQ_CUT:
        pq.voltage_cut = (int32_t)value;
        break;
    case PARAM_PQ_SAG_TIME:
        pq.sag_debounce_seconds = (uint16_t)value;
        break;
    case PARAM_PQ_SWELL_TIME:
        pq.swell_debounce_seconds = (uint16_t)value;
        break;
    case PARAM_PQ_CUT_TIME:
        pq.cut_debounce_seconds = (uint16_t)value;
        break;
    default:
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    nd_pq_config_set(state->pq, &pq);
    return ND_OK;
}

static void reset_pq_phase(nd_pq_state_t *pq, const nd_reg_obj_row_t *row)
{
    nd_pq_state_view_t view;
    nd_pq_state_get(pq, &view);
    uint8_t index = (uint8_t)(row->phase - 1u);
    switch ((nd_pq_stat_kind_t)row->sub_id) {
    case ND_PQ_STAT_SAG_COUNT:
    case ND_PQ_STAT_SAG_DURATION:
    case ND_PQ_STAT_SAG_MAGNITUDE:
        view.sag_phase_count[index] = 0;
        view.sag_phase_duration[index] = 0;
        view.sag_phase_magnitude[index] = 0;
        view.sag_phase_timer[index] = 0;
        view.sag_phase_active[index] = 0;
        nd_pq_state_set(pq, &view);
        return;
    case ND_PQ_STAT_SWELL_COUNT:
    case ND_PQ_STAT_SWELL_DURATION:
    case ND_PQ_STAT_SWELL_MAGNITUDE:
        view.swell_phase_count[index] = 0;
        view.swell_phase_duration[index] = 0;
        view.swell_phase_magnitude[index] = 0;
        view.swell_phase_timer[index] = 0;
        view.swell_phase_active[index] = 0;
        nd_pq_state_set(pq, &view);
        return;
    default:
        return;
    }
}

int nd_ic_register_action(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                          uint8_t method_id, nd_axdr_reader_t *in,
                          nd_axdr_writer_t *out)
{
    nd_idis_register_state_t *state = ctx;
    (void)client_sap;
    (void)in;
    (void)out;
    if (state == NULL || ln == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (method_id != 1) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    const nd_reg_param_row_t *param = find_param_row(ln);
    if (param != NULL) {
        return param_reset(state, param);
    }
    const nd_reg_obj_row_t *obj = find_reg_obj_row(ln);
    if (obj != NULL) {
        switch ((nd_reg_obj_family_t)obj->family) {
        case ND_REG_FAMILY_PQ_STAT:
            if (state->pq == NULL) {
                return ND_ERR_OPERATION_NOT_POSSIBLE;
            }
            if (state->phases != 0u && obj->phase > state->phases) {
                return ND_ERR_OBJECT_UNDEFINED;
            }
            reset_pq_phase(state->pq, obj);
            return ND_OK;
        case ND_REG_FAMILY_AVERAGE:
        case ND_REG_FAMILY_MEASUREMENT:
            if (state->phases != 0u && obj->phase > state->phases) {
                return ND_ERR_OBJECT_UNDEFINED;
            }
            return ND_OK;
        default:
            return ND_ERR_OPERATION_NOT_POSSIBLE;
        }
    }
    nd_idis_energy_map_t map;
    if (nd_idis_energy_map(ln, &map) == 0) {
        if (state->energy == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        nd_energy_set_reset(state->energy, map.first);
        if (map.combine != 0) {
            nd_energy_set_reset(state->energy, map.second);
        }
        /* A reset is not a pulse; persist it before reporting success. */
        if (state->save_energy != NULL
            && state->save_energy(state->save_ctx) != 0) {
            return ND_ERR_OPERATION_NOT_POSSIBLE;
        }
        return ND_OK;
    }
    return ND_ERR_OPERATION_NOT_POSSIBLE;
}
