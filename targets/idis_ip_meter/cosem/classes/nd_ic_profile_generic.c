#include "targets/idis_ip_meter/cosem/classes/nd_ic_profile_generic.h"

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

static int profile_matches(const nd_idis_profile_state_t *profile,
                           const nd_obis_t *ln)
{
    return profile != NULL && ln != NULL && nd_obis_eq(ln, &profile->ln);
}

static void put_capture_object(nd_axdr_writer_t *out,
                               const nd_capture_object_t *capture)
{
    nd_axdr_put_structure_header(out, 4);
    nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(out, capture->class_id);
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, 6);
    nd_axdr_put_octets(out, (const uint8_t *)&capture->ln, 6);
    nd_axdr_put_tag(out, ND_AXDR_INTEGER);
    nd_axdr_put_u8(out, capture->attribute_id);
    nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(out, capture->data_index);
}

int nd_ic_profile_generic_get(void *ctx, uint8_t client_sap,
                              const nd_obis_t *ln, uint8_t attribute_id,
                              const nd_axdr_reader_t *selector,
                              nd_axdr_writer_t *out)
{
    nd_idis_profile_state_t *profile = ctx;
    (void)client_sap;
    (void)selector;

    if (!profile_matches(profile, ln) || out == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }

    switch (attribute_id) {
    case 1:
        nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
        nd_axdr_put_length(out, 6);
        nd_axdr_put_octets(out, (const uint8_t *)&profile->ln, 6);
        break;
    case 2: {
        uint16_t entries = nd_profile_store_entries(&profile->store);
        uint8_t record[ND_IDIS_PROFILE_RECORD_MAX];
        nd_axdr_put_array_header(out, entries);
        for (uint16_t index = 0; index < entries; index++) {
            size_t length = 0;
            if (nd_profile_store_read(&profile->store, index, record,
                                      sizeof(record), &length) != 0) {
                return ND_ERR_OPERATION_NOT_POSSIBLE;
            }
            nd_axdr_put_structure_header(out, profile->capture_count);
            nd_axdr_put_octets(out, record, length);
        }
        break;
    }
    case 3:
        nd_axdr_put_array_header(out, profile->capture_count);
        for (uint8_t index = 0; index < profile->capture_count; index++) {
            put_capture_object(out, &profile->captures[index]);
        }
        break;
    case 4:
        nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
        nd_axdr_put_u32(out, profile->capture_period);
        break;
    case 5:
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, 1); /* FIFO */
        break;
    case 6:
        nd_axdr_put_structure_header(out, 0);
        break;
    case 7:
        nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
        nd_axdr_put_u32(out, nd_profile_store_entries(&profile->store));
        break;
    case 8:
        nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
        nd_axdr_put_u32(out, nd_profile_store_capacity(&profile->store));
        break;
    default:
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }

    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_profile_generic_action(void *ctx, uint8_t client_sap,
                                 const nd_obis_t *ln, uint8_t method_id,
                                 nd_axdr_reader_t *in, nd_axdr_writer_t *out)
{
    nd_idis_profile_state_t *profile = ctx;
    (void)client_sap;
    (void)in;
    (void)out;

    if (!profile_matches(profile, ln)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }

    switch (method_id) {
    case 1:
        nd_profile_store_reset(&profile->store);
        return ND_OK;
    case 2: {
        if (profile->port == NULL || profile->clock == NULL
            || profile->clock->read == NULL) {
            return ND_ERR_OPERATION_NOT_POSSIBLE;
        }
        nd_dlms_datetime_t now;
        if (profile->clock->read(profile->clock->ctx, &now) != 0) {
            return ND_ERR_OPERATION_NOT_POSSIBLE;
        }
        nd_clock_value_t clock = {
            .time = {
                .second = now.second,
                .minute = now.minute,
                .hour = now.hour,
                .day = now.day,
                .month = now.month,
                .year = now.year,
            },
            .deviation = now.deviation,
            .status = now.status,
        };
        return nd_idis_profile_capture(profile, profile->port, client_sap,
                                       &clock);
    }
    default:
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
}
