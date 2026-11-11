#include "targets/idis_ip_meter/cosem/classes/nd_ic_clock.h"

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

static void put_datetime(nd_axdr_writer_t *out, const nd_dlms_datetime_t *time)
{
    nd_axdr_put_u16(out, time->year);
    nd_axdr_put_u8(out, time->month);
    nd_axdr_put_u8(out, time->day);
    nd_axdr_put_u8(out, time->day_of_week);
    nd_axdr_put_u8(out, time->hour);
    nd_axdr_put_u8(out, time->minute);
    nd_axdr_put_u8(out, time->second);
    nd_axdr_put_u8(out, time->hundredths);
    nd_axdr_put_i16(out, time->deviation);
    nd_axdr_put_u8(out, time->status);
}

int nd_ic_clock_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                    uint8_t attribute_id,
                    const nd_axdr_reader_t *selector,
                    nd_axdr_writer_t *out)
{
    nd_idis_clock_state_t *state = ctx;
    (void)client_sap;
    (void)selector;

    if (state == NULL || state->port == NULL || ln == NULL
        || !nd_obis_eq(ln, &ND_OBIS_CLOCK)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }

    switch (attribute_id) {
    case 1: {
        const uint8_t logical_name[6] = {ln->a, ln->b, ln->c,
                                         ln->d, ln->e, ln->f};
        nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
        nd_axdr_put_length(out, sizeof(logical_name));
        nd_axdr_put_octets(out, logical_name, sizeof(logical_name));
        break;
    }
    case 2: {
        nd_dlms_datetime_t now;
        if (state->port->read == NULL || state->port->read(state->port->ctx,
                                                           &now) != 0) {
            return ND_ERR_OPERATION_NOT_POSSIBLE;
        }
        nd_axdr_put_tag(out, ND_AXDR_DATE_TIME);
        put_datetime(out, &now);
        break;
    }
    default:
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }

    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}
