#include "targets/idis_ip_meter/cosem/classes/nd_ic_register.h"

#include "targets/idis_ip_meter/mapper_idis/nd_idis_energy.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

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

static int average_channel_for(const nd_obis_t *ln)
{
    if (nd_obis_eq(ln, &ND_OBIS_AVERAGE_VOLTAGE_L1)) {
        return 0;
    }
    if (nd_obis_eq(ln, &ND_OBIS_AVERAGE_VOLTAGE_L2)) {
        return 1;
    }
    if (nd_obis_eq(ln, &ND_OBIS_AVERAGE_VOLTAGE_L3)) {
        return 2;
    }
    if (nd_obis_eq(ln, &ND_OBIS_AVERAGE_CURRENT_L1)) {
        return 3;
    }
    if (nd_obis_eq(ln, &ND_OBIS_AVERAGE_CURRENT_L2)) {
        return 4;
    }
    if (nd_obis_eq(ln, &ND_OBIS_AVERAGE_CURRENT_L3)) {
        return 5;
    }
    return -1;
}

static int measurement_for(const nd_obis_t *ln, nd_measure_quantity_t *quantity,
                           uint8_t *phase)
{
    if (nd_obis_eq(ln, &ND_OBIS_VOLTAGE_L1)) {
        *quantity = ND_MEASURE_VOLTAGE;
        *phase = 1;
    } else if (nd_obis_eq(ln, &ND_OBIS_VOLTAGE_L2)) {
        *quantity = ND_MEASURE_VOLTAGE;
        *phase = 2;
    } else if (nd_obis_eq(ln, &ND_OBIS_VOLTAGE_L3)) {
        *quantity = ND_MEASURE_VOLTAGE;
        *phase = 3;
    } else if (nd_obis_eq(ln, &ND_OBIS_CURRENT_L1)) {
        *quantity = ND_MEASURE_CURRENT;
        *phase = 1;
    } else if (nd_obis_eq(ln, &ND_OBIS_CURRENT_L2)) {
        *quantity = ND_MEASURE_CURRENT;
        *phase = 2;
    } else if (nd_obis_eq(ln, &ND_OBIS_CURRENT_L3)) {
        *quantity = ND_MEASURE_CURRENT;
        *phase = 3;
    } else if (nd_obis_eq(ln, &ND_OBIS_ACTIVE_POWER_IMPORT)) {
        *quantity = ND_MEASURE_ACTIVE_POWER;
        *phase = 0;
    } else if (nd_obis_eq(ln, &ND_OBIS_POWER_FACTOR)) {
        *quantity = ND_MEASURE_POWER_FACTOR;
        *phase = 0;
    } else if (nd_obis_eq(ln, &ND_OBIS_FREQUENCY)) {
        *quantity = ND_MEASURE_FREQUENCY;
        *phase = 0;
    } else {
        return -1;
    }
    return 0;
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
    int average_channel = average_channel_for(ln);
    if (average_channel >= 0) {
        if (state->average == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        nd_measurement_value_t value;
        if (nd_idis_average_get(state->average, (uint8_t)average_channel,
                                &value) != 0) {
            return ND_ERR_OPERATION_NOT_POSSIBLE;
        }
        if (attribute_id == 2) {
            nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
            nd_axdr_put_u32(out, (uint32_t)value.value);
        } else if (attribute_id == 3) {
            nd_axdr_put_structure_header(out, 2);
            nd_axdr_put_tag(out, ND_AXDR_INTEGER);
            nd_axdr_put_u8(out, (uint8_t)value.scaler);
            nd_axdr_put_tag(out, ND_AXDR_ENUM);
            nd_axdr_put_u8(out, wire_unit(value.unit));
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        return nd_axdr_writer_ok(out) ? ND_OK
                                      : ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    nd_idis_energy_map_t map;
    if (nd_idis_energy_map(ln, &map) == 0) {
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
    if (state->measurement == NULL || state->measurement->read == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    nd_measure_quantity_t quantity;
    uint8_t phase;
    if (measurement_for(ln, &quantity, &phase) != 0) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    nd_measurement_value_t value;
    if (state->measurement->read(state->measurement->ctx, quantity, phase,
                                 &value) != 0) {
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
    default:
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}
