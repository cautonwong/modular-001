#include "targets/idis_ip_meter/cosem/classes/nd_ic_data.h"

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

static void put_logical_name(nd_axdr_writer_t *out, const nd_obis_t *ln)
{
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, 6);
    nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
}

int nd_ic_data_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                   uint8_t attribute_id,
                   const nd_axdr_reader_t *selector,
                   nd_axdr_writer_t *out)
{
    nd_idis_event_state_t *state = ctx;
    (void)client_sap;
    (void)selector;

    if (state == NULL || ln == NULL || out == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }

    if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_STANDARD)) {
        if (attribute_id == 1) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2) {
            nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
            nd_axdr_put_u8(out, state->latest_event_code);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
    } else if (nd_obis_eq(ln, &ND_OBIS_ALARM_REGISTER_1)) {
        if (attribute_id == 1) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2) {
            nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
            nd_axdr_put_u32(out, nd_alarm_bits(&state->alarm, 0));
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
    } else if (nd_obis_eq(ln, &ND_OBIS_EVENT_COUNTER_1)) {
        if (attribute_id == 1) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2) {
            nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
            nd_axdr_put_u32(out, state->counters[0]);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
    } else {
        return ND_ERR_OBJECT_UNDEFINED;
    }

    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}
