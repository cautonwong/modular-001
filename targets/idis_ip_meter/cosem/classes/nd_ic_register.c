#include "targets/idis_ip_meter/cosem/classes/nd_ic_register.h"

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

int nd_ic_register_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id,
                       const nd_axdr_reader_t *selector,
                       nd_axdr_writer_t *out)
{
    nd_idis_register_state_t *state = ctx;
    (void)client_sap;
    (void)selector;

    if (state == NULL || state->measurement == NULL
        || state->measurement->read == NULL || ln == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (!nd_obis_eq(ln, &ND_OBIS_VOLTAGE_L1)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }

    nd_measurement_value_t value;
    if (state->measurement->read(state->measurement->ctx, ND_MEASURE_VOLTAGE,
                                 1, &value) != 0) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }

    switch (attribute_id) {
    case 2:
        nd_axdr_put_u32(out, (uint32_t)value.value);
        break;
    case 3:
        /* shortcut: skeleton writes scaler/unit without A-XDR structure tags. */
        nd_axdr_put_u8(out, (uint8_t)value.scaler);
        nd_axdr_put_u8(out, value.unit);
        break;
    default:
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}
