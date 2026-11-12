#include "targets/idis_ip_meter/cosem/classes/nd_ic_push.h"

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

void nd_ic_push_init(nd_push_state_t *state)
{
    if (state != NULL) {
        *state = (nd_push_state_t){0};
    }
}

static int is_push_ln(const nd_obis_t *ln)
{
    return nd_obis_eq(ln, &ND_OBIS_PUSH_0) || nd_obis_eq(ln, &ND_OBIS_PUSH_1)
        || nd_obis_eq(ln, &ND_OBIS_PUSH_2) || nd_obis_eq(ln, &ND_OBIS_PUSH_3)
        || nd_obis_eq(ln, &ND_OBIS_PUSH_4) || nd_obis_eq(ln, &ND_OBIS_PUSH_5)
        || nd_obis_eq(ln, &ND_OBIS_PUSH_6) || nd_obis_eq(ln, &ND_OBIS_PUSH_7);
}

int nd_ic_push_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                   uint8_t attribute_id, const nd_axdr_reader_t *selector,
                   nd_axdr_writer_t *out)
{
    (void)ctx;
    (void)client_sap;
    (void)selector;
    if (ln == NULL || out == NULL || !is_push_ln(ln)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id != 1) {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, 6);
    nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_push_action(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                      uint8_t method_id, nd_axdr_reader_t *in,
                      nd_axdr_writer_t *out)
{
    nd_push_state_t *state = ctx;
    (void)client_sap;
    (void)out;
    if (state == NULL || ln == NULL || !is_push_ln(ln)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (method_id != 1) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    uint8_t destination = 0;
    if (in != NULL && nd_axdr_remaining(in) > 0) {
        uint8_t tag = nd_axdr_get_tag(in);
        if (tag == ND_AXDR_UNSIGNED) {
            destination = nd_axdr_get_u8(in);
        } else if (tag == ND_AXDR_LONG_UNSIGNED) {
            uint16_t value = nd_axdr_get_u16(in);
            destination = value > 0xFF ? 0 : (uint8_t)value;
        } else {
            return ND_ERR_TYPE_MISMATCH;
        }
        if (!nd_axdr_reader_ok(in)) {
            return ND_ERR_TYPE_MISMATCH;
        }
    }
    state->destination = destination;
    state->has_destination = 1;
    state->pushes++;
    /* The transport layer consumes the request counter; this skeleton has no
     * network medium yet. */
    return ND_OK;
}
