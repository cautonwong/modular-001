#include "targets/idis_ip_meter/cosem/classes/nd_ic_calendar.h"

#include <string.h>

#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

static nd_calendar_bank_t bank_view(nd_idis_calendar_bank_t *storage)
{
    return (nd_calendar_bank_t){
        .name = storage->name,
        .season_count = storage->season_count,
        .week_count = storage->week_count,
        .day_count = storage->day_count,
        .seasons = storage->seasons,
        .weeks = storage->weeks,
        .days = storage->days,
        .special_day_count = 0,
        .special_days = NULL,
    };
}

static void bind_days(nd_idis_calendar_bank_t *storage)
{
    for (uint8_t index = 0; index < ND_IDIS_CAL_MAX_DAYS; index++) {
        storage->days[index].actions = storage->actions[index];
        storage->days[index].action_count = storage->action_count[index];
    }
}

void nd_idis_calendar_init(nd_idis_calendar_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
    bind_days(&state->active);
    bind_days(&state->passive);
    state->calendar.active = bank_view(&state->active);
    state->calendar.passive = bank_view(&state->passive);
}

static void deep_activate(nd_idis_calendar_state_t *state)
{
    state->active = state->passive;
    bind_days(&state->active);
    state->calendar.active = bank_view(&state->active);
    state->calendar.passive = bank_view(&state->passive);
    state->calendar.has_passive = 0;
}

static int read_string(nd_axdr_reader_t *in, uint8_t *data, uint8_t max,
                       uint8_t *length)
{
    if (nd_axdr_get_tag(in) != ND_AXDR_OCTET_STRING) {
        return -1;
    }
    uint16_t len = nd_axdr_get_length(in);
    if (len > max) {
        return -1;
    }
    nd_axdr_get_octets(in, data, len);
    *length = (uint8_t)len;
    return nd_axdr_reader_ok(in) ? 0 : -1;
}

static int read_name(nd_axdr_reader_t *in, nd_calendar_name_t *name)
{
    return read_string(in, name->data, ND_CALENDAR_NAME_MAX, &name->len);
}

static int read_datetime(nd_axdr_reader_t *in, nd_calendar_datetime_t *out)
{
    uint8_t data[12];
    uint8_t length = 0;
    if (read_string(in, data, sizeof(data), &length) != 0 || length != 12) {
        return -1;
    }
    *out = (nd_calendar_datetime_t){0};
    if (data[0] == 0xFF && data[1] == 0xFF) {
        out->wildcard_mask |= ND_CALENDAR_WILD_YEAR;
    } else {
        out->year = (uint16_t)((uint16_t)data[0] << 8 | data[1]);
    }
    if (data[2] == 0xFF) {
        out->wildcard_mask |= ND_CALENDAR_WILD_MONTH;
    } else {
        out->month = data[2];
    }
    if (data[3] == 0xFF) {
        out->wildcard_mask |= ND_CALENDAR_WILD_DAY;
    } else {
        out->day = data[3];
    }
    out->hour = data[5] == 0xFF ? 0 : data[5];
    out->minute = data[6] == 0xFF ? 0 : data[6];
    out->second = data[7] == 0xFF ? 0 : data[7];
    if (data[5] == 0xFF) {
        out->wildcard_mask |= ND_CALENDAR_WILD_HOUR;
    }
    if (data[6] == 0xFF) {
        out->wildcard_mask |= ND_CALENDAR_WILD_MINUTE;
    }
    if (data[7] == 0xFF) {
        out->wildcard_mask |= ND_CALENDAR_WILD_SECOND;
    }
    return 0;
}

static void put_string(nd_axdr_writer_t *out, const uint8_t *data, uint8_t len)
{
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, len);
    nd_axdr_put_octets(out, data, len);
}

static void put_datetime(nd_axdr_writer_t *out,
                         const nd_calendar_datetime_t *value)
{
    uint8_t data[12] = {0};
    data[0] = (uint8_t)(value->year >> 8);
    data[1] = (uint8_t)value->year;
    data[2] = value->month;
    data[3] = value->day;
    data[5] = value->hour;
    data[6] = value->minute;
    data[7] = value->second;
    if (value->wildcard_mask & ND_CALENDAR_WILD_YEAR) {
        data[0] = data[1] = 0xFF;
    }
    if (value->wildcard_mask & ND_CALENDAR_WILD_MONTH) {
        data[2] = 0xFF;
    }
    if (value->wildcard_mask & ND_CALENDAR_WILD_DAY) {
        data[3] = 0xFF;
    }
    if (value->wildcard_mask & ND_CALENDAR_WILD_HOUR) {
        data[5] = 0xFF;
    }
    if (value->wildcard_mask & ND_CALENDAR_WILD_MINUTE) {
        data[6] = 0xFF;
    }
    if (value->wildcard_mask & ND_CALENDAR_WILD_SECOND) {
        data[7] = 0xFF;
    }
    put_string(out, data, sizeof(data));
}

static void put_name(nd_axdr_writer_t *out, const nd_calendar_name_t *name)
{
    put_string(out, name->data, name->len);
}

static void put_bank(nd_axdr_writer_t *out, const nd_idis_calendar_bank_t *bank,
                     uint8_t attribute_id)
{
    if (attribute_id == 3 || attribute_id == 7) {
        nd_axdr_put_array_header(out, bank->season_count);
        for (uint8_t index = 0; index < bank->season_count; index++) {
            const nd_calendar_season_t *season = &bank->seasons[index];
            nd_axdr_put_structure_header(out, 3);
            put_name(out, &season->name);
            put_datetime(out, &season->start);
            put_name(out, &season->week);
        }
    } else if (attribute_id == 4 || attribute_id == 8) {
        nd_axdr_put_array_header(out, bank->week_count);
        for (uint8_t index = 0; index < bank->week_count; index++) {
            const nd_calendar_week_t *week = &bank->weeks[index];
            nd_axdr_put_structure_header(out, 8);
            put_name(out, &week->name);
            for (uint8_t day = 0; day < 7; day++) {
                nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
                nd_axdr_put_u8(out, week->day_ids[day]);
            }
        }
    } else if (attribute_id == 5 || attribute_id == 9) {
        nd_axdr_put_array_header(out, bank->day_count);
        for (uint8_t index = 0; index < bank->day_count; index++) {
            const nd_calendar_day_t *day = &bank->days[index];
            nd_axdr_put_structure_header(out, 2);
            nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
            nd_axdr_put_u8(out, day->day_id);
            nd_axdr_put_array_header(out, day->action_count);
            for (uint8_t action = 0; action < day->action_count; action++) {
                const nd_calendar_action_t *item = &day->actions[action];
                nd_axdr_put_structure_header(out, 3);
                put_string(out, (const uint8_t *)&item->start, 4);
                put_string(out, item->script_ln, sizeof(item->script_ln));
                nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
                nd_axdr_put_u16(out, item->script_selector);
            }
        }
    }
}

int nd_ic_calendar_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id, const nd_axdr_reader_t *selector,
                       nd_axdr_writer_t *out)
{
    nd_idis_calendar_state_t *state = ctx;
    (void)client_sap;
    (void)selector;
    if (state == NULL || ln == NULL || out == NULL
        || !nd_obis_eq(ln, &ND_OBIS_ACTIVITY_CALENDAR)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 1) {
        put_string(out, (const uint8_t *)ln, 6);
    } else if (attribute_id == 2) {
        put_name(out, &state->active.name);
    } else if (attribute_id >= 3 && attribute_id <= 5) {
        put_bank(out, &state->active, attribute_id);
    } else if (attribute_id == 6) {
        put_name(out, &state->passive.name);
    } else if (attribute_id >= 7 && attribute_id <= 9) {
        put_bank(out, &state->passive, attribute_id);
    } else if (attribute_id == 10) {
        put_datetime(out, &state->calendar.activate_time);
    } else {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}

static int read_bank(nd_axdr_reader_t *in, nd_idis_calendar_bank_t *bank,
                     uint8_t attribute_id)
{
    if (nd_axdr_get_tag(in) != ND_AXDR_ARRAY) {
        return -1;
    }
    uint16_t count = nd_axdr_get_length(in);
    if (attribute_id == 7) {
        if (count > ND_IDIS_CAL_MAX_SEASONS) {
            return -1;
        }
        bank->season_count = (uint8_t)count;
        for (uint16_t index = 0; index < count; index++) {
            if (nd_axdr_get_tag(in) != ND_AXDR_STRUCTURE
                || nd_axdr_get_length(in) != 3) {
                return -1;
            }
            nd_calendar_season_t *season = &bank->seasons[index];
            if (read_name(in, &season->name) != 0
                || read_datetime(in, &season->start) != 0
                || read_name(in, &season->week) != 0) {
                return -1;
            }
        }
    } else if (attribute_id == 8) {
        if (count > ND_IDIS_CAL_MAX_WEEKS) {
            return -1;
        }
        bank->week_count = (uint8_t)count;
        for (uint16_t index = 0; index < count; index++) {
            if (nd_axdr_get_tag(in) != ND_AXDR_STRUCTURE
                || nd_axdr_get_length(in) != 8) {
                return -1;
            }
            nd_calendar_week_t *week = &bank->weeks[index];
            if (read_name(in, &week->name) != 0) {
                return -1;
            }
            for (uint8_t day = 0; day < 7; day++) {
                if (nd_axdr_get_tag(in) != ND_AXDR_UNSIGNED) {
                    return -1;
                }
                week->day_ids[day] = nd_axdr_get_u8(in);
            }
        }
    } else if (attribute_id == 9) {
        if (count > ND_IDIS_CAL_MAX_DAYS) {
            return -1;
        }
        bank->day_count = (uint8_t)count;
        for (uint16_t index = 0; index < count; index++) {
            if (nd_axdr_get_tag(in) != ND_AXDR_STRUCTURE
                || nd_axdr_get_length(in) != 2
                || nd_axdr_get_tag(in) != ND_AXDR_UNSIGNED) {
                return -1;
            }
            bank->days[index].day_id = nd_axdr_get_u8(in);
            if (nd_axdr_get_tag(in) != ND_AXDR_ARRAY) {
                return -1;
            }
            uint16_t action_count = nd_axdr_get_length(in);
            if (action_count > ND_IDIS_CAL_MAX_ACTIONS) {
                return -1;
            }
            bank->action_count[index] = (uint8_t)action_count;
            bank->days[index].actions = bank->actions[index];
            bank->days[index].action_count = (uint8_t)action_count;
            for (uint16_t action = 0; action < action_count; action++) {
                if (nd_axdr_get_tag(in) != ND_AXDR_STRUCTURE
                    || nd_axdr_get_length(in) != 3) {
                    return -1;
                }
                nd_calendar_action_t *item = &bank->actions[index][action];
                uint8_t time_length = 0;
                uint8_t script_length = 0;
                if (read_string(in, (uint8_t *)&item->start, 4,
                                &time_length) != 0
                    || time_length != 4
                    || read_string(in, item->script_ln, 6,
                                   &script_length) != 0
                    || script_length != 6
                    || nd_axdr_get_tag(in) != ND_AXDR_LONG_UNSIGNED) {
                    return -1;
                }
                item->script_selector = nd_axdr_get_u16(in);
            }
        }
    } else {
        return -1;
    }
    return nd_axdr_reader_ok(in) ? 0 : -1;
}

int nd_ic_calendar_set(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                       uint8_t attribute_id, nd_axdr_reader_t *in)
{
    nd_idis_calendar_state_t *state = ctx;
    (void)client_sap;
    if (state == NULL || ln == NULL || in == NULL
        || !nd_obis_eq(ln, &ND_OBIS_ACTIVITY_CALENDAR)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 6) {
        if (read_name(in, &state->passive.name) != 0) {
            return ND_ERR_TYPE_MISMATCH;
        }
        state->calendar.passive = bank_view(&state->passive);
        state->calendar.has_passive = 1;
        return ND_OK;
    }
    if (attribute_id == 10) {
        if (read_datetime(in, &state->calendar.activate_time) != 0) {
            return ND_ERR_TYPE_MISMATCH;
        }
        state->calendar.has_passive = 1;
        return ND_OK;
    }
    if (attribute_id >= 7 && attribute_id <= 9) {
        if (read_bank(in, &state->passive, attribute_id) != 0) {
            return ND_ERR_TYPE_MISMATCH;
        }
        state->calendar.passive = bank_view(&state->passive);
        state->calendar.has_passive = 1;
        return ND_OK;
    }
    return ND_ERR_ATTRIBUTE_UNDEFINED;
}

int nd_ic_calendar_action(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                          uint8_t method_id, nd_axdr_reader_t *in,
                          nd_axdr_writer_t *out)
{
    nd_idis_calendar_state_t *state = ctx;
    (void)client_sap;
    (void)in;
    (void)out;
    if (state == NULL || ln == NULL
        || !nd_obis_eq(ln, &ND_OBIS_ACTIVITY_CALENDAR)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (method_id != 1 || !state->calendar.has_passive) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    deep_activate(state);
    return ND_OK;
}

int nd_idis_calendar_tick(nd_idis_calendar_state_t *state,
                          const nd_datetime_t *now)
{
    if (state == NULL || now == NULL || !state->calendar.has_passive) {
        return 0;
    }
    if (!nd_calendar_activation_due(&state->calendar, now)) {
        return 0;
    }
    deep_activate(state);
    return 1;
}
