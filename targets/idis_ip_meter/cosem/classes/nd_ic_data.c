#include "targets/idis_ip_meter/cosem/classes/nd_ic_data.h"

#include "targets/idis_ip_meter/cosem/nd_idis_objects.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

static void put_logical_name(nd_axdr_writer_t *out, const nd_obis_t *ln)
{
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, 6);
    nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
}

static nd_idis_profile_state_t *status_profile(nd_idis_objects_t *objects,
                                                const nd_obis_t *ln)
{
    if (nd_obis_eq(ln, &ND_OBIS_PROFILE_STATUS_1)) {
        return nd_idis_profiles_find(&objects->profiles, &ND_OBIS_LOAD_PROFILE_1);
    }
    if (nd_obis_eq(ln, &ND_OBIS_PROFILE_STATUS_2)) {
        return nd_idis_profiles_find(&objects->profiles, &ND_OBIS_LOAD_PROFILE_2);
    }
    if (nd_obis_eq(ln, &ND_OBIS_PROFILE_STATUS_PQ)) {
        return nd_idis_profiles_find(&objects->profiles, &ND_OBIS_PQ_PROFILE);
    }
    return NULL;
}

static int event_object_category(const nd_obis_t *ln,
                                 nd_idis_event_log_category_t *category)
{
    if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_STANDARD)) {
        *category = ND_IDIS_EVENT_LOG_STANDARD;
    } else if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_FRAUD)) {
        *category = ND_IDIS_EVENT_LOG_FRAUD;
    } else if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_DISCONNECTOR)) {
        *category = ND_IDIS_EVENT_LOG_DISCONNECTOR;
    } else if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_MBUS)) {
        *category = ND_IDIS_EVENT_LOG_MBUS;
    } else if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_PQ)) {
        *category = ND_IDIS_EVENT_LOG_PQ;
    } else if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_COMM)) {
        *category = ND_IDIS_EVENT_LOG_COMMUNICATION;
    } else if (nd_obis_eq(ln, &ND_OBIS_EVENT_OBJECT_COMM_DETAILS)) {
        *category = ND_IDIS_EVENT_LOG_COMMUNICATION;
    } else {
        return -1;
    }
    return 0;
}

int nd_ic_data_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                   uint8_t attribute_id,
                   const nd_axdr_reader_t *selector,
                   nd_axdr_writer_t *out)
{
    nd_idis_objects_t *objects = ctx;
    (void)client_sap;
    (void)selector;
    if (objects == NULL || ln == NULL || out == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    nd_idis_event_state_t *state = &objects->event;
    nd_idis_profile_state_t *profile = status_profile(objects, ln);
    nd_idis_event_log_category_t category;
    if (profile != NULL) {
        if (attribute_id == 1) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2) {
            nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
            nd_axdr_put_u8(out, profile->status);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
    } else if (event_object_category(ln, &category) == 0) {
        if (attribute_id == 1) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2) {
            nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
            nd_axdr_put_u8(out, nd_idis_event_latest_code(state, category));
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
    } else if (nd_obis_eq(ln, &ND_OBIS_ACTIVE_TARIFF)) {
        if (attribute_id == 1) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2) {
            /* Mask name of the active Register activation - Energy mask. */
            const nd_register_activation_state_t *active =
                &objects->activation.energy;
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out, active->length);
            nd_axdr_put_octets(out, active->mask, active->length);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
    } else {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}
