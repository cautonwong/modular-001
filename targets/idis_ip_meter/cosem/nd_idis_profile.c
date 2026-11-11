#include "targets/idis_ip_meter/cosem/nd_idis_profile.h"

#include <string.h>

#include "domain/freeze/schedule.h"

int nd_idis_profile_init(nd_idis_profile_state_t *profile, nd_store_t *store,
                         uint32_t base_offset, uint16_t capacity,
                         uint16_t slot_size, const nd_obis_t *ln,
                         const nd_clock_port_t *clock,
                         const nd_capture_object_t *captures,
                         uint8_t capture_count, uint16_t capture_period)
{
    if (profile == NULL || store == NULL || ln == NULL
        || capture_count > ND_IDIS_PROFILE_MAX_CAPTURES
        || (captures == NULL && capture_count != 0)) {
        return -1;
    }
    memset(profile, 0, sizeof(*profile));
    profile->ln = *ln;
    profile->clock = clock;
    profile->capture_count = capture_count;
    profile->capture_period = capture_period;
    for (uint8_t index = 0; index < capture_count; index++) {
        profile->captures[index] = captures[index];
    }
    return nd_profile_store_init(&profile->store, store, base_offset, capacity,
                                 slot_size);
}

int nd_idis_profile_capture(nd_idis_profile_state_t *profile,
                            const nd_cosem_port_t *port, uint8_t client_sap,
                            const nd_clock_value_t *now)
{
    if (profile == NULL || port == NULL) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }

    nd_axdr_writer_t writer;
    nd_axdr_writer_init(&writer, profile->record, sizeof(profile->record));
    for (uint8_t index = 0; index < profile->capture_count; index++) {
        const nd_capture_object_t *capture = &profile->captures[index];
        int result = port->get(port->ctx, client_sap, capture->class_id,
                               &capture->ln, capture->attribute_id, NULL,
                               &writer);
        if (result != ND_OK) {
            return result;
        }
    }
    if (writer.len == 0) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }

    nd_clock_value_t zero = {0};
    const nd_clock_value_t *time = now != NULL ? now : &zero;
    return nd_profile_store_append(&profile->store, &time->time, time->status,
                                   profile->record, writer.len) == 0
               ? ND_OK
               : ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_idis_profile_on_second(nd_idis_profile_state_t *profile,
                              const nd_cosem_port_t *port, uint8_t client_sap,
                              const nd_clock_value_t *now)
{
    if (profile == NULL || now == NULL || profile->capture_period == 0) {
        return 0;
    }
    if (profile->capture_period % 60u == 0) {
        nd_freeze_period_t period = {
            .valid = 1,
            .interval = (uint16_t)(profile->capture_period / 60u),
        };
        if (!nd_freeze_period_due(&now->time, &period, 1)) {
            return 0;
        }
    } else {
        uint32_t seconds = (uint32_t)now->time.hour * 3600u
                         + (uint32_t)now->time.minute * 60u + now->time.second;
        if (seconds % profile->capture_period != 0) {
            return 0;
        }
    }
    return nd_idis_profile_capture(profile, port, client_sap, now) == ND_OK
               ? 1
               : -1;
}
