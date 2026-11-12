#include "targets/idis_ip_meter/cosem/classes/nd_ic_register_activation.h"

#include <string.h>

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

void nd_ic_register_activation_init(nd_register_activation_t *state)
{
    if (state != NULL) {
        memset(state, 0, sizeof(*state));
    }
}

static nd_register_activation_state_t *state_for(
    nd_register_activation_t *state, const nd_obis_t *ln)
{
    if (state == NULL || ln == NULL) {
        return NULL;
    }
    if (nd_obis_eq(ln, &ND_OBIS_TARIFF_ACTIVE_MASK_1)) {
        return &state->energy;
    }
    if (nd_obis_eq(ln, &ND_OBIS_TARIFF_ACTIVE_MASK_2)) {
        return &state->demand;
    }
    return NULL;
}

int nd_ic_register_activation_get(void *ctx, uint8_t client_sap,
                                  const nd_obis_t *ln, uint8_t attribute_id,
                                  const nd_axdr_reader_t *selector,
                                  nd_axdr_writer_t *out)
{
    nd_register_activation_state_t *state = state_for(ctx, ln);
    (void)client_sap;
    (void)selector;
    if (state == NULL || out == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 1) {
        nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
        nd_axdr_put_length(out, 6);
        nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
    } else if (attribute_id == 4) {
        nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
        nd_axdr_put_length(out, state->length);
        nd_axdr_put_octets(out, state->mask, state->length);
    } else {
        /* register_assignment and mask_list are configuration data that the
         * skeleton does not model. */
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_register_activation_set(void *ctx, uint8_t client_sap,
                                  const nd_obis_t *ln, uint8_t attribute_id,
                                  nd_axdr_reader_t *in)
{
    nd_register_activation_state_t *state = state_for(ctx, ln);
    (void)client_sap;
    if (state == NULL || in == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id != 4) {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    if (nd_axdr_get_tag(in) != ND_AXDR_OCTET_STRING) {
        return ND_ERR_TYPE_MISMATCH;
    }
    uint16_t length = nd_axdr_get_length(in);
    if (length > ND_ACTIVE_MASK_MAX) {
        return ND_ERR_TYPE_MISMATCH;
    }
    nd_axdr_get_octets(in, state->mask, length);
    if (!nd_axdr_reader_ok(in)) {
        return ND_ERR_TYPE_MISMATCH;
    }
    state->length = (uint8_t)length;
    return ND_OK;
}
