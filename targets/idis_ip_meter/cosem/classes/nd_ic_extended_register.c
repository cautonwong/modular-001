#include "targets/idis_ip_meter/cosem/classes/nd_ic_extended_register.h"

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

static void put_datetime(nd_axdr_writer_t *out, const nd_datetime_t *time)
{
    uint8_t data[12] = {0};
    data[0] = (uint8_t)(time->year >> 8);
    data[1] = (uint8_t)time->year;
    data[2] = time->month;
    data[3] = time->day;
    data[5] = time->hour;
    data[6] = time->minute;
    data[7] = time->second;
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, sizeof(data));
    nd_axdr_put_octets(out, data, sizeof(data));
}

static nd_idis_extended_state_t *state_for(void *ctx, const nd_obis_t *ln)
{
    if (ctx == NULL || ln == NULL || ln->a < 1 || ln->a > 4 || ln->b != 0
        || ln->d != 6 || ln->e > 4 || ln->f != 255) {
        return NULL;
    }
    uint8_t index = (uint8_t)((ln->a - 1) * 5 + ln->e);
    return &((nd_idis_extended_state_t *)ctx)[index];
}

int nd_ic_extended_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id, const nd_axdr_reader_t *selector,
                       nd_axdr_writer_t *out)
{
    nd_idis_extended_state_t *state = state_for(ctx, ln);
    (void)client_sap;
    (void)selector;
    if (state == NULL || out == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    switch (attribute_id) {
    case 1:
        nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
        nd_axdr_put_length(out, 6);
        nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
        break;
    case 2:
        nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
        nd_axdr_put_u32(out, state->value);
        break;
    case 3:
        nd_axdr_put_structure_header(out, 2);
        nd_axdr_put_tag(out, ND_AXDR_INTEGER);
        nd_axdr_put_u8(out, 0);
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, 27); /* W */
        break;
    case 4:
        nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
        nd_axdr_put_u8(out, state->status);
        break;
    case 5:
        put_datetime(out, &state->capture_time);
        break;
    default:
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}
