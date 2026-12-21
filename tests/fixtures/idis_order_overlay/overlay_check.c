#include <stdint.h>
#include <string.h>

#include "components/profiles/idis_pack3/cosem/classes/nd_ic_association.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_data.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_register.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_capture.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_profile_table.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "components/storage/memory/byte_store.h"

static int fake_clock_read(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    *now = (nd_dlms_datetime_t){
        .year = 2026,
        .month = 11,
        .day = 11,
        .hour = 12,
    };
    return 0;
}

int main(void)
{
    nd_clock_port_t clock = {.ctx = NULL, .read = fake_clock_read};
    nd_store_t store = {0};
    nd_idis_profile_config_t configs[ND_IDIS_PROFILE_TABLE_COUNT];
    if (nd_idis_profile_table_build(configs, ND_IDIS_PROFILE_TABLE_COUNT,
                                    &store, &clock, NULL)
        != ND_IDIS_PROFILE_TABLE_COUNT) {
        return 1;
    }
    const nd_obis_t new_load1 = {1, 0, 99, 1, 90, 255};
    const nd_obis_t old_load1 = {1, 0, 99, 1, 0, 255};
    const nd_obis_t new_billing = {0, 0, 98, 1, 90, 255};
    const nd_obis_t old_billing = {0, 0, 98, 1, 0, 255};
    if (memcmp(&configs[1].ln, &new_load1, sizeof(new_load1)) != 0) {
        return 13;
    }
    if (memcmp(&configs[0].ln, &new_billing, sizeof(new_billing)) != 0) {
        return 24;
    }
    for (uint8_t i = 0; i < ND_IDIS_PROFILE_TABLE_COUNT; i++) {
        if (memcmp(&configs[i].ln, &old_load1, sizeof(old_load1)) == 0
            || memcmp(&configs[i].ln, &old_billing, sizeof(old_billing)) == 0) {
            return 14;
        }
    }
    if (configs[0].capacity != 24u || configs[0].capture_count != 6u
        || configs[0].base_offset != 0u || configs[0].slot_size != 128u) {
        return 2;
    }
    const nd_obis_t new_ln = {1, 0, 0, 9, 90, 255};
    if (configs[0].captures[5].class_id != ND_IC_REGISTER
        || configs[0].captures[5].attribute_id != 2u
        || memcmp(&configs[0].captures[5].ln, &new_ln, sizeof(new_ln)) != 0) {
        return 3;
    }
    uint32_t total = 0u;
    int saw_old_ln = 0;
    nd_obis_t old_clock_shift = {1, 0, 0, 9, 11, 255};
    for (uint8_t i = 0; i < ND_IDIS_PROFILE_TABLE_COUNT; i++) {
        total += configs[i].capture_count;
        for (uint8_t j = 0; j < configs[i].capture_count; j++) {
            if (memcmp(&configs[i].captures[j].ln, &old_clock_shift,
                       sizeof(old_clock_shift)) == 0) {
                saw_old_ln = 1;
            }
        }
    }
    if (total != 97u || saw_old_ln) {
        return 4;
    }

    nd_idis_objects_t objects = {0};
    nd_pq_config_t pq_config = {
        .voltage_sag = 2000,
        .voltage_swell = 2500,
        .frequency_min = 4900,
        .frequency_max = 5100,
        .unbalance_permille = 50,
        .debounce_seconds = 1,
        .phase_count = 3,
    };
    nd_idis_pq_init(nd_pq_state_of(&objects.pq), &pq_config);
    objects.reg.pq = nd_pq_state_of(&objects.pq);

    uint8_t buffer[16];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_register_get(&objects.reg, 16, &old_clock_shift, 1, NULL, &out)
        == ND_OK) {
        return 5;
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_register_get(&objects.reg, 16, &new_ln, 1, NULL, &out) != ND_OK
        || out.len != 8u || buffer[0] != ND_AXDR_OCTET_STRING) {
        return 6;
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_cosem_port_get(&objects, 16, ND_IC_REGISTER,
                          &ND_OBIS_POWER_FAILURE_DURATION, 1, NULL,
                          &out) == ND_OK) {
        return 7;
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_register_get(&objects.reg, 16, &ND_OBIS_PQ_SWELL_TIME, 3,
                           NULL, &out) != ND_OK
        || out.len != 6u || buffer[3] != 1u || buffer[5] != 8u) {
        return 8;
    }
    if (nd_ic_register_action(&objects.reg, 16, &ND_OBIS_PQ_SWELL_TIME, 1,
                              NULL, NULL) != ND_OK) {
        return 9;
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_register_get(&objects.reg, 16, &ND_OBIS_PQ_SWELL_TIME, 2,
                           NULL, &out) != ND_OK
        || out.len != 3u || buffer[1] != 0u || buffer[2] != 17u) {
        return 10;
    }
    uint8_t encoded[2];
    nd_axdr_writer_t in_writer;
    nd_axdr_writer_init(&in_writer, encoded, sizeof(encoded));
    nd_axdr_put_tag(&in_writer, ND_AXDR_UNSIGNED);
    nd_axdr_put_u8(&in_writer, 5u);
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, encoded, in_writer.len);
    if (nd_ic_register_set(&objects.reg, 16, &ND_OBIS_MEASUREMENT_PERIOD_3, 2,
                           &in) != ND_ERR_ACCESS_DENIED
        || objects.reg.measurement_period_3 != 0u) {
        return 11;
    }
    if (nd_ic_register_action(&objects.reg, 16,
                              &ND_OBIS_PQ_SAG_THRESHOLD, 1, NULL,
                              NULL) != ND_ERR_ACCESS_DENIED) {
        return 12;
    }

    static uint8_t billing_memory[1024];
    nd_byte_store_t billing_byte_store;
    nd_byte_store_init(&billing_byte_store, billing_memory,
                       sizeof(billing_memory));
    static uint8_t profile_memory[1024];
    nd_byte_store_t profile_byte_store;
    nd_byte_store_init(&profile_byte_store, profile_memory,
                       sizeof(profile_memory));
    nd_idis_profile_config_t profile_configs[2];
    profile_configs[0] = configs[0];
    profile_configs[0].store = nd_byte_store_port(&billing_byte_store);
    profile_configs[0].base_offset = 0u;
    profile_configs[0].capacity = 2u;
    profile_configs[0].slot_size = 128u;
    profile_configs[0].sector_size = 4096u;
    profile_configs[0].store_opts.legacy_base_offset =
        ND_PROFILE_STORE_LEGACY_NONE;
    profile_configs[0].store_opts.watchdog = NULL;
    profile_configs[1] = configs[1];
    profile_configs[1].store = nd_byte_store_port(&profile_byte_store);
    profile_configs[1].base_offset = 0u;
    profile_configs[1].capacity = 2u;
    profile_configs[1].slot_size = 128u;
    profile_configs[1].sector_size = 4096u;
    profile_configs[1].store_opts.legacy_base_offset =
        ND_PROFILE_STORE_LEGACY_NONE;
    profile_configs[1].store_opts.watchdog = NULL;
    if (nd_idis_profiles_init(&objects.profiles, profile_configs, 2, 0, NULL)
        != 0) {
        return 15;
    }
    nd_idis_profiles_bind_port(&objects.profiles, &objects);
    nd_idis_profile_state_t *load1 =
        nd_idis_profiles_find(&objects.profiles, &new_load1);
    if (load1 == NULL
        || nd_idis_profiles_find(&objects.profiles, &old_load1) != NULL) {
        return 16;
    }
    nd_idis_profile_set_status(load1, 7u);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_data_get(&objects, 16, &ND_OBIS_PROFILE_STATUS_1, 2, NULL, &out)
            != ND_OK
        || out.len != 2u || buffer[1] != 7u) {
        return 17;
    }

    const nd_obis_t old_pq_dur = {1, 0, 32, 33, 0, 255};
    const nd_obis_t new_pq_dur = {1, 0, 32, 33, 90, 255};
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_register_get(&objects.reg, 16, &old_pq_dur, 2, NULL, &out)
        != ND_ERR_OBJECT_UNDEFINED) {
        return 18;
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_register_get(&objects.reg, 16, &new_pq_dur, 3, NULL, &out)
            != ND_OK
        || out.len != 6u || buffer[3] != 1u || buffer[5] != 8u) {
        return 19;
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_cosem_port_get(&objects, 16, ND_IC_EXTENDED_REGISTER,
                          &new_pq_dur, 3, NULL, &out) != ND_OK
        || out.len != 6u || buffer[3] != 1u || buffer[5] != 8u) {
        return 37;
    }

    const nd_obis_t old_ldn = {0, 0, 42, 0, 0, 255};
    const nd_obis_t new_ldn = {0, 0, 42, 0, 90, 255};
    objects.ldn_len = 3u;
    objects.ldn[0] = 'L';
    objects.ldn[1] = 'D';
    objects.ldn[2] = 'N';
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_data_get(&objects, 16, &old_ldn, 2, NULL, &out)
        != ND_ERR_OBJECT_UNDEFINED) {
        return 20;
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_ic_data_get(&objects, 16, &new_ldn, 2, NULL, &out) != ND_OK
        || out.len != 5u || buffer[0] != ND_AXDR_OCTET_STRING
        || buffer[1] != 3u || memcmp(buffer + 2, "LDN", 3) != 0) {
        return 21;
    }

    objects.event.error_register = 0x11u;
    uint8_t set_buffer[8];
    nd_axdr_writer_t set_writer;
    nd_axdr_writer_init(&set_writer, set_buffer, sizeof(set_buffer));
    nd_axdr_put_tag(&set_writer, ND_AXDR_UNSIGNED);
    nd_axdr_put_u8(&set_writer, 0x55u);
    nd_axdr_reader_t set_in;
    nd_axdr_reader_init(&set_in, set_buffer, set_writer.len);
    if (nd_ic_data_set(&objects, 16, &ND_OBIS_ERROR_REGISTER, 2, &set_in)
            != ND_ERR_OBJECT_UNDEFINED
        || objects.event.error_register != 0x11u) {
        return 22;
    }
    nd_axdr_writer_init(&set_writer, set_buffer, sizeof(set_buffer));
    nd_axdr_put_tag(&set_writer, ND_AXDR_UNSIGNED);
    nd_axdr_put_u8(&set_writer, 0x77u);
    nd_axdr_reader_init(&set_in, set_buffer, set_writer.len);
    if (nd_ic_data_set(&objects, 16, &ND_OBIS_ALARM_FILTER_1, 2, &set_in)
            != ND_OK
        || objects.event.alarm.filters[0] != 0x77u) {
        return 23;
    }

    nd_idis_script_init(&objects.scripts);
    nd_idis_script_bind_port(&objects.scripts, &objects);
    objects.event.counters[0] = 0u;
    objects.event.counters[1] = 0u;
    if (nd_idis_script_execute(&objects.scripts, &objects, 1,
                               &ND_OBIS_SCRIPT_MDI, 1) != ND_OK) {
        return 26;
    }
    if (objects.event.counters[1] != 1u) {
        return 27;
    }
    objects.remote_client = 1u;
    if (nd_cosem_port_action(&objects, 1, ND_IC_SCRIPT_TABLE,
                             &ND_OBIS_SCRIPT_TARIFF, 1, NULL, NULL)
        != ND_ERR_ACCESS_DENIED) {
        return 28;
    }
    if (nd_cosem_port_action(&objects, 1, ND_IC_SCRIPT_TABLE,
                             &ND_OBIS_SCRIPT_MBUS_FUNCTION_CONTROL, 1,
                             NULL, NULL) != ND_ERR_ACCESS_DENIED) {
        return 36;
    }
    objects.remote_client = 0u;
    int found_image = 0;
    for (uint8_t index = 0; index < objects.scripts.count; index++) {
        const nd_script_table_t *script_table = &objects.scripts.tables[index];
        if (memcmp(&script_table->ln, &ND_OBIS_SCRIPT_IMAGE,
                   sizeof(nd_obis_t)) != 0) {
            continue;
        }
        found_image = 1;
        if (script_table->script_count != 1u
            || script_table->scripts[0].action_count != 1u
            || script_table->scripts[0].actions[0].param_len != 2u
            || script_table->scripts[0].actions[0].param[0] != 0x0Fu
            || script_table->scripts[0].actions[0].param[1] != 0x01u) {
            return 29;
        }
    }
    if (!found_image) {
        return 30;
    }

    if (nd_ic_data_is_capture_u32(&ND_OBIS_ALARM_REGISTER_1) != 0
        || nd_ic_data_is_capture_u32(&ND_OBIS_EVENT_COUNTER_1) != 1) {
        return 31;
    }
    nd_capture_object_t capture = {
        .class_id = ND_IC_DATA,
        .ln = ND_OBIS_ALARM_REGISTER_1,
        .attribute_id = 2u,
        .data_index = 0u,
    };
    nd_capture_value_t capture_value = {.type = ND_CAPTURE_UNSIGNED};
    capture_value.value.unsigned_value = 0x42u;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_idis_capture_write(&capture, &capture_value, &out) != 0
        || out.len != 2u || buffer[0] != ND_AXDR_UNSIGNED
        || buffer[1] != 0x42u) {
        return 33;
    }
    capture.ln = ND_OBIS_EVENT_COUNTER_1;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    if (nd_idis_capture_write(&capture, &capture_value, &out) != 0
        || out.len != 5u || buffer[0] != ND_AXDR_DOUBLE_LONG_UNSIGNED
        || buffer[1] != 0u || buffer[4] != 0x42u) {
        return 34;
    }

    nd_idis_association_t association;
    nd_idis_association_init(&association);
    if (association.association.base.count != 5u
        || association.sap_count != 1u
        || memcmp(&association.sap_list[0].ln, &ND_OBIS_ASSOCIATION,
                  sizeof(nd_obis_t)) != 0) {
        return 35;
    }
    return 0;
}
