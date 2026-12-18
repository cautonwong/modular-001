#include "components/profiles/idis_pack3/cosem/classes/nd_ic_data.h"

#include <string.h>

#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"

typedef enum {
    ND_DATA_KIND_SECURITY_FC = 1,
    ND_DATA_KIND_FIRMWARE_ID = 2,
    ND_DATA_KIND_FIRMWARE_SIG = 3,
    ND_DATA_KIND_PROFILE_STATUS = 4,
    ND_DATA_KIND_EVENT_OBJECT = 5,
    ND_DATA_KIND_ALARM_REG_1 = 6,
    ND_DATA_KIND_EVENT_COUNTER = 7,
    ND_DATA_KIND_U32_SLOT = 8,
    ND_DATA_KIND_POWER_FAIL_COUNT = 9,
    ND_DATA_KIND_LOCAL_CLOCK = 10,
    ND_DATA_KIND_CONSUMER = 11,
    ND_DATA_KIND_LDN = 12,
    ND_DATA_KIND_DEVICE_ID = 13,
    ND_DATA_KIND_MBUS_DEVICE_ID = 14,
    ND_DATA_KIND_ACTIVE_TARIFF = 15,
} nd_data_kind_t;

#define ND_DATA_FLAG_WRITABLE 0x01u
#define ND_DATA_FLAG_CAPTURE_U32 0x02u

typedef struct {
    nd_obis_t ln;     /* 6 B: canonical logical name */
    uint8_t kind;     /* 1 B: nd_data_kind_t */
    uint8_t index;    /* 1 B: slot / channel / category / target index */
    uint8_t flags;    /* 1 B: ND_DATA_FLAG_* */
    uint8_t aux;      /* 1 B: MBUS device id sub-index */
} nd_data_row_t;

_Static_assert(sizeof(nd_data_row_t) == 10u,
               "data object row must stay 10 bytes");

#include "nd_ic_data_table.inc"

_Static_assert(ND_IDIS_DATA_COUNT <= 255u,
               "data object binary-search index must fit uint8_t");
_Static_assert(ND_IDIS_DATA_PROFILE_TARGET_COUNT <= 255u,
               "profile target index must fit uint8_t");

static const nd_data_row_t *find_data_row(const nd_obis_t *ln)
{
    uint8_t low = 0u;
    uint8_t high = (uint8_t)ND_IDIS_DATA_COUNT;

    if (ln == NULL) {
        return NULL;
    }
    while (low < high) {
        uint8_t middle = (uint8_t)(low + (high - low) / 2u);
        int order = memcmp(ln, &nd_data_rows[middle].ln, sizeof(nd_obis_t));
        if (order == 0) {
            return &nd_data_rows[middle];
        }
        if (order < 0) {
            high = middle;
        } else {
            low = (uint8_t)(middle + 1u);
        }
    }
    return NULL;
}

int nd_ic_data_is_capture_u32(const nd_obis_t *ln)
{
    const nd_data_row_t *row = find_data_row(ln);
    return row != NULL && (row->flags & ND_DATA_FLAG_CAPTURE_U32) != 0u;
}

static void put_logical_name(nd_axdr_writer_t *out, const nd_obis_t *ln)
{
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, 6);
    nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
}

static uint32_t *data_u32_slot(nd_idis_objects_t *objects, uint8_t index)
{
    switch (index) {
    case 0u:
        return &objects->event.alarm.registers[1];
    case 1u:
        return &objects->event.alarm.filters[0];
    case 2u:
        return &objects->event.alarm.filters[1];
    case 3u:
        return &objects->event.descriptors[0];
    case 4u:
        return &objects->event.descriptors[1];
    case 5u:
        return &objects->event.error_register;
    default:
        return NULL;
    }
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
    const nd_data_row_t *row = find_data_row(ln);
    if (row == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    nd_idis_event_state_t *state = &objects->event;
    switch ((nd_data_kind_t)row->kind) {
    case ND_DATA_KIND_SECURITY_FC:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
            nd_axdr_put_u32(out, objects->security_fc_rx[row->index]);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_FIRMWARE_ID:
    case ND_DATA_KIND_FIRMWARE_SIG:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            int is_id = row->kind == ND_DATA_KIND_FIRMWARE_ID;
            const uint8_t *data = is_id
                ? objects->firmware_id[row->index]
                : objects->firmware_sig[row->index];
            uint8_t length = is_id
                ? objects->firmware_id_len[row->index]
                : objects->firmware_sig_len[row->index];
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out, length);
            nd_axdr_put_octets(out, data, length);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_PROFILE_STATUS: {
        nd_idis_profile_state_t *profile = nd_idis_profiles_find(
            &objects->profiles, &nd_data_profile_targets[row->index]);
        if (profile == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
            nd_axdr_put_u8(out, profile->status);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    }
    case ND_DATA_KIND_EVENT_OBJECT:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
            nd_axdr_put_u8(
                out, nd_idis_event_latest_code(
                         state, (nd_idis_event_log_category_t)row->index));
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_ALARM_REG_1:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
            nd_axdr_put_u32(out, nd_alarm_bits(&state->alarm, 0));
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_EVENT_COUNTER:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
            nd_axdr_put_u32(out, state->counters[row->index]);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_U32_SLOT: {
        const uint32_t *value = data_u32_slot(objects, row->index);
        if (value == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_DOUBLE_LONG_UNSIGNED);
            nd_axdr_put_u32(out, *value);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    }
    case ND_DATA_KIND_POWER_FAIL_COUNT:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
            nd_power_failure_state_view_t pf;
            nd_power_failure_state_get(
                nd_power_failure_state_of(&objects->power_failure), &pf);
            nd_axdr_put_u16(out, row->index == 0u ? pf.count
                                                  : pf.long_count);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_LOCAL_CLOCK:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_dlms_datetime_t now = {0};
            if (objects->clock.port != NULL
                && objects->clock.port->read != NULL) {
                (void)objects->clock.port->read(objects->clock.port->ctx,
                                                &now);
            }
            if (row->index == 0u) {
                uint8_t time[4] = {now.hour, now.minute, now.second,
                                   now.hundredths};
                nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
                nd_axdr_put_length(out, sizeof(time));
                nd_axdr_put_octets(out, time, sizeof(time));
            } else {
                uint8_t date[5] = {(uint8_t)(now.year >> 8),
                                   (uint8_t)now.year, now.month, now.day,
                                   now.day_of_week};
                nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
                nd_axdr_put_length(out, sizeof(date));
                nd_axdr_put_octets(out, date, sizeof(date));
            }
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_CONSUMER:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            int text = row->index == 0u;
            const uint8_t *data =
                text ? objects->consumer_text : objects->consumer_code;
            uint8_t length =
                text ? objects->consumer_text_len : objects->consumer_code_len;
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out, length);
            nd_axdr_put_octets(out, data, length);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_LDN:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out, objects->ldn_len);
            nd_axdr_put_octets(out, objects->ldn, objects->ldn_len);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_DEVICE_ID:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out, objects->device_id_len[row->index]);
            nd_axdr_put_octets(out, objects->device_id[row->index],
                               objects->device_id_len[row->index]);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    case ND_DATA_KIND_MBUS_DEVICE_ID: {
        uint8_t channel = row->index;
        uint8_t id = row->aux;
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out,
                               objects->mbus.device_id_len[channel][id]);
            nd_axdr_put_octets(out, objects->mbus.device_id[channel][id],
                               objects->mbus.device_id_len[channel][id]);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    }
    case ND_DATA_KIND_ACTIVE_TARIFF:
        if (attribute_id == 1u) {
            put_logical_name(out, ln);
        } else if (attribute_id == 2u) {
            const nd_register_activation_state_t *active =
                &objects->activation.energy;
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out, active->length);
            nd_axdr_put_octets(out, active->mask, active->length);
        } else {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        break;
    default:
        return ND_ERR_OBJECT_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK : ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_data_set(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                   uint8_t attribute_id, nd_axdr_reader_t *in)
{
    nd_idis_objects_t *objects = ctx;
    (void)client_sap;
    const nd_data_row_t *row = find_data_row(ln);
    if (objects == NULL || row == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if ((row->flags & ND_DATA_FLAG_WRITABLE) == 0u) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    switch ((nd_data_kind_t)row->kind) {
    case ND_DATA_KIND_MBUS_DEVICE_ID: {
        uint8_t channel = row->index;
        uint8_t id = row->aux;
        if (attribute_id != 2u || in == NULL
            || nd_axdr_get_tag(in) != ND_AXDR_OCTET_STRING) {
            return ND_ERR_TYPE_MISMATCH;
        }
        uint16_t length = nd_axdr_get_length(in);
        if (length > sizeof(objects->mbus.device_id[channel][id])) {
            return ND_ERR_TYPE_MISMATCH;
        }
        nd_axdr_get_octets(in, objects->mbus.device_id[channel][id],
                           length);
        if (!nd_axdr_reader_ok(in)) {
            return ND_ERR_TYPE_MISMATCH;
        }
        objects->mbus.device_id_len[channel][id] = (uint8_t)length;
        return ND_OK;
    }
    case ND_DATA_KIND_CONSUMER: {
        int text = row->index == 0u;
        uint8_t *data = text ? objects->consumer_text : objects->consumer_code;
        uint8_t *length = text ? &objects->consumer_text_len
                               : &objects->consumer_code_len;
        if (attribute_id != 2u || in == NULL
            || nd_axdr_get_tag(in) != ND_AXDR_OCTET_STRING) {
            return ND_ERR_TYPE_MISMATCH;
        }
        uint16_t size = nd_axdr_get_length(in);
        if (size > 64u) {
            return ND_ERR_TYPE_MISMATCH;
        }
        nd_axdr_get_octets(in, data, size);
        if (!nd_axdr_reader_ok(in)) {
            return ND_ERR_TYPE_MISMATCH;
        }
        *length = (uint8_t)size;
        return ND_OK;
    }
    case ND_DATA_KIND_U32_SLOT: {
        uint32_t *target = data_u32_slot(objects, row->index);
        if (target == NULL || in == NULL) {
            return ND_ERR_OBJECT_UNDEFINED;
        }
        if (attribute_id != 2u) {
            return ND_ERR_ATTRIBUTE_UNDEFINED;
        }
        uint8_t tag = nd_axdr_get_tag(in);
        uint32_t value = 0;
        if (tag == ND_AXDR_DOUBLE_LONG_UNSIGNED) {
            value = nd_axdr_get_u32(in);
        } else if (tag == ND_AXDR_LONG_UNSIGNED) {
            value = nd_axdr_get_u16(in);
        } else if (tag == ND_AXDR_UNSIGNED) {
            value = nd_axdr_get_u8(in);
        } else {
            return ND_ERR_TYPE_MISMATCH;
        }
        if (!nd_axdr_reader_ok(in)) {
            return ND_ERR_TYPE_MISMATCH;
        }
        *target = value;
        return ND_OK;
    }
    default:
        return ND_ERR_OBJECT_UNDEFINED;
    }
}

#define ND_IDIS_POWER_MAGIC 0x504F5731u

typedef struct {
    uint32_t magic;
    nd_power_failure_state_view_t state;
} nd_idis_power_record_t;

int nd_idis_power_save(const nd_power_failure_state_t *state,
                       nd_store_t *store, uint32_t offset)
{
    if (state == NULL || store == NULL) {
        return -1;
    }
    nd_idis_power_record_t record = {.magic = ND_IDIS_POWER_MAGIC};
    nd_power_failure_state_get(state, &record.state);
    return nd_store_write(store, offset, (const uint8_t *)&record,
                          sizeof(record));
}

int nd_idis_power_load(nd_power_failure_state_t *state, nd_store_t *store,
                       uint32_t offset)
{
    if (state == NULL || store == NULL) {
        return -1;
    }
    nd_idis_power_record_t record;
    if (nd_store_read(store, offset, (uint8_t *)&record, sizeof(record)) != 0
        || record.magic != ND_IDIS_POWER_MAGIC) {
        return -1;
    }
    nd_power_failure_state_set(state, &record.state);
    return 0;
}
