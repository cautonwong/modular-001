#include "unity.h"

#include <string.h>

#include "application/adapters/dl698/event_oad_view.h"
#include "application/adapters/dl698/fr_698.h"
#include "application/adapters/dl698/fr_698_env.h"
#include "application/adapters/dl698/record_capture_view.h"
#include "application/ports/resource_access.h"
#include "components/core/types/utils.h"
#include "targets/stategrid_meter/app/events/event_data_port.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/app/port.h"
#include "targets/stategrid_meter/persistence/meter_base_view.h"

static uint32_t catalog_map_oad[RECORD_ID_END];
static uint8_t catalog_map_mode[RECORD_ID_END];
static uint8_t catalog_map_present[RECORD_ID_END];

static struct record_storage_id_info_t info_out;
static int info_ret;

static uint32_t capture_list_out[51];

static uint32_t nd_get_obj;
static uint16_t nd_get_capacity;
static int16_t nd_get_ret;

static int16_t nd_size_ret;
static enum format_conversion_mode format_mode;
static int format_ret;

static uint8_t visible_ret;
static uint8_t meter_wr_set_time;

static uint32_t sequence_ram[8];
static uint32_t sequence_index_value;
static uint32_t sequence_written;
static uint32_t offset_written;
static uint32_t offset_read_value;

static uint8_t power_state;
static uint16_t active_report_cmdtype;
static uint32_t power_on_sec_accum;
static uint16_t active_report_sec_limit;

static int report_645_calls;
static uint32_t report_645_oad;
static int report_3320_calls;
static uint32_t report_3320_oad;

int nd_event_catalog_lookup(uint16_t record_id, nd_event_catalog_entry_t *entry)
{
    if (record_id >= RECORD_ID_END || !catalog_map_present[record_id]) {
        return 0;
    }
    entry->oad = catalog_map_oad[record_id];
    entry->mode = catalog_map_mode[record_id];
    return 1;
}

int get_record_id_info(void *instance, uint32_t oad,
                       struct record_storage_id_info_t *info)
{
    (void)instance;
    (void)oad;
    *info = info_out;
    return info_ret;
}

int get_capture_list(void *instance, uint32_t oad, uint32_t *rcsd_list,
                     uint8_t mode)
{
    (void)instance;
    (void)oad;
    (void)mode;
    memcpy(rcsd_list, capture_list_out, sizeof(capture_list_out));
    return 1;
}

int16_t nd_get(void *instance, uint32_t id, uint8_t *buf, uint16_t buf_size,
               void *ctx)
{
    (void)instance;
    (void)ctx;
    nd_get_obj = id;
    nd_get_capacity = buf_size;
    if (nd_get_ret > 0) {
        memset(buf, 0x5A, (size_t)nd_get_ret);
    }
    return nd_get_ret;
}

int16_t nd_size(void *instance, uint8_t *buf, uint32_t id)
{
    (void)instance;
    (void)buf;
    (void)id;
    return nd_size_ret;
}

int record_change_format(void *instance, uint8_t *des, uint8_t *src,
                         uint32_t oad_req, uint32_t oad_src,
                         enum format_conversion_mode mode)
{
    (void)instance;
    (void)des;
    (void)src;
    (void)oad_req;
    (void)oad_src;
    format_mode = mode;
    return format_ret;
}

uint32_t nd_record_capture_oad(nd_record_capture_kind_t kind, uint32_t oad,
                               uint8_t program_first_is_time_set)
{
    (void)kind;
    (void)program_first_is_time_set;
    return oad;
}

uint8_t nd_record_capture_visible(uint8_t mode, uint32_t oad,
                                  nd_record_kind_t kind)
{
    (void)mode;
    (void)oad;
    (void)kind;
    return visible_ret;
}

uint8_t *nd_mb_meter_wr_set_time_flag_ptr(void *instance)
{
    (void)instance;
    return &meter_wr_set_time;
}

uint32_t *nd_mb_minute_freeze_seq_ptr(void *instance)
{
    (void)instance;
    return sequence_ram;
}

uint8_t *nd_fr698_power_state(void *instance)
{
    (void)instance;
    return &power_state;
}

uint16_t *nd_mb_active_report_cmdtype_ptr(void *instance)
{
    (void)instance;
    return &active_report_cmdtype;
}

uint32_t *nd_mb_power_on_sec_accum_ptr(void *instance)
{
    (void)instance;
    return &power_on_sec_accum;
}

uint16_t *nd_mb_active_report_sec_limit_ptr(void *instance)
{
    (void)instance;
    return &active_report_sec_limit;
}

uint32_t nd_mb_offset_power_on_sec_accum(void)
{
    return 0x2000;
}

uint32_t nd_mb_offset_persistent_section_start(void)
{
    return 0x1000;
}

void clear_active_report_time_count(void *instance, enum active_report_type_t type)
{
    (void)instance;
    (void)type;
}

void report_645state_judge(void *instance, uint32_t OAD_State698)
{
    (void)instance;
    report_645_calls++;
    report_645_oad = OAD_State698;
}

void report_3320list_add(void *instance, uint32_t oad, struct context_698_t *ctx)
{
    (void)instance;
    (void)ctx;
    report_3320_calls++;
    report_3320_oad = oad;
}

int16_t nd_get_index_port(const nd_resource_port_t *port, uint32_t index,
                          uint8_t *buf, uint16_t length)
{
    (void)port;
    (void)index;
    memcpy(buf, &sequence_index_value, length < 4 ? length : 4);
    return (int16_t)length;
}

int16_t nd_set_index_port(const nd_resource_port_t *port, uint32_t index,
                          uint8_t *buf, uint16_t length)
{
    (void)port;
    (void)index;
    memcpy(&sequence_written, buf, length < 4 ? length : 4);
    return (int16_t)length;
}

int16_t nd_get_offset_port(const nd_resource_port_t *port, uint32_t offset,
                           uint8_t *buf, uint16_t length)
{
    (void)port;
    (void)offset;
    memcpy(buf, &offset_read_value, length < 4 ? length : 4);
    return (int16_t)length;
}

int16_t nd_set_offset_port(const nd_resource_port_t *port, uint32_t offset,
                           uint8_t *buf, uint16_t length)
{
    (void)port;
    (void)buf;
    offset_written = offset;
    (void)length;
    return (int16_t)length;
}


uint32_t *nd_mb_report_2015_state_ptr(void *instance)
{
    static uint32_t state[4];
    (void)instance;
    return state;
}

void report_stat_reset_from_698(void *instance, uint32_t bit)
{
    (void)instance;
    (void)bit;
}

void report_2015state_judge(void *instance, struct context_698_t *ctx)
{
    (void)instance;
    (void)ctx;
}

void report_645stat_clear(void *instance)
{
    (void)instance;
}

void report_3320list_2015state_clear(void *instance, struct context_698_t *ctx)
{
    (void)instance;
    (void)ctx;
}

void rtc_format_change_from_tm(struct tm *time, uint8_t *p)
{
    (void)time;
    p[0] = 0x40;
    p[1] = 0x41;
    p[2] = 0x42;
    p[3] = 0x43;
    p[4] = 0x44;
    p[5] = 0x45;
    p[6] = 0x46;
}

void setUp(void)
{
    memset(catalog_map_oad, 0, sizeof(catalog_map_oad));
    memset(catalog_map_mode, 0, sizeof(catalog_map_mode));
    memset(catalog_map_present, 0, sizeof(catalog_map_present));
    catalog_map_present[0] = 1;
    catalog_map_oad[0] = 0x30220200;
    catalog_map_mode[0] = ND_EVENT_MODE_START;
    catalog_map_present[MinuteFreeze1] = 1;
    catalog_map_oad[MinuteFreeze1] = 0x50020200;
    catalog_map_mode[MinuteFreeze1] = ND_EVENT_MODE_END;
    catalog_map_present[MinuteFreeze2] = 1;
    catalog_map_oad[MinuteFreeze2] = 0x50022200;
    catalog_map_mode[MinuteFreeze2] = ND_EVENT_MODE_END;
    memset(&info_out, 0, sizeof(info_out));
    info_out.save_index = 0x01020304;
    info_out.sequence_index = 42;
    info_ret = 1;
    memset(capture_list_out, 0, sizeof(capture_list_out));
    capture_list_out[0] = 2;
    capture_list_out[1] = 0x20220200;
    capture_list_out[2] = 0x20210200;
    nd_get_obj = 0;
    nd_get_capacity = 0;
    nd_get_ret = 4;
    nd_size_ret = 6;
    format_mode = RFC_WRITE;
    format_ret = 5;
    visible_ret = 1;
    meter_wr_set_time = 0;
    memset(sequence_ram, 0, sizeof(sequence_ram));
    sequence_ram[0] = 0x11223344;
    sequence_index_value = 0x55667788;
    sequence_written = 0;
    offset_written = 0;
    offset_read_value = 0;
    power_state = 0;
    active_report_cmdtype = 0;
    power_on_sec_accum = 0;
    active_report_sec_limit = 0;
    report_645_calls = 0;
    report_645_oad = 0;
    report_3320_calls = 0;
    report_3320_oad = 0;
}

void tearDown(void)
{
}

static void test_record_mode_and_slot(void)
{
    uint8_t mode = 0;
    uint32_t save = 0;
    const nd_event_data_port_t *port = nd_event_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->record_mode(NULL, 0, &mode));
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_MODE_START, mode);
    TEST_ASSERT_EQUAL_INT(0, port->record_slot(NULL, 0, &save));
    TEST_ASSERT_EQUAL_HEX32(0x01020304, save);

    catalog_map_present[0] = 0;
    TEST_ASSERT_EQUAL_INT(-1, port->record_mode(NULL, 0, &mode));
    TEST_ASSERT_EQUAL_INT(-1, port->record_slot(NULL, 0, &save));

    catalog_map_present[0] = 1;
    info_ret = 0;
    TEST_ASSERT_EQUAL_INT(-1, port->record_slot(NULL, 0, &save));
}

static void test_capture_list_copies_count_and_keys(void)
{
    uint32_t list[51];
    const nd_event_data_port_t *port = nd_event_data_port();

    memset(list, 0, sizeof(list));
    capture_list_out[0] = 3;
    TEST_ASSERT_EQUAL_INT(0, port->capture_list(NULL, 0, list, 4));
    TEST_ASSERT_EQUAL_UINT32(3, list[0]);
    TEST_ASSERT_EQUAL_HEX32(0x20220200, list[1]);
    TEST_ASSERT_EQUAL_HEX32(0x20210200, list[2]);

    memset(list, 0, sizeof(list));
    TEST_ASSERT_EQUAL_INT(0, port->capture_list(NULL, 0, list, 2));
    TEST_ASSERT_EQUAL_UINT32(1, list[0]);
}

static void test_capture_value_uses_payload_match(void)
{
    static const uint8_t payload[] = {
        0x20, 0x22, 0x02, 0x00, 2, 0xAA, 0xBB,
    };
    uint8_t out[8] = {0};
    const nd_event_data_port_t *port = nd_event_data_port();

    format_ret = -1;
    TEST_ASSERT_EQUAL_INT(2, port->capture_value(NULL, 0, 0x20220200,
                                                 ND_EVENT_MODE_START, payload,
                                                 out, sizeof(out)));
    TEST_ASSERT_EQUAL_INT(0, nd_get_capacity);
    TEST_ASSERT_EQUAL_HEX8(0xAA, out[0]);
    TEST_ASSERT_EQUAL_HEX8(0xBB, out[1]);
}

static void test_capture_value_encodes_and_converts(void)
{
    uint8_t out[8] = {0};
    const nd_event_data_port_t *port = nd_event_data_port();

    TEST_ASSERT_EQUAL_INT(5, port->capture_value(NULL, 0, 0x20220200,
                                                 ND_EVENT_MODE_START, NULL,
                                                 out, 123));
    TEST_ASSERT_EQUAL_HEX32(0x20220200, nd_get_obj);
    TEST_ASSERT_EQUAL_UINT16(123, nd_get_capacity);
    TEST_ASSERT_EQUAL(RFC_WRITE, format_mode);

    nd_get_ret = 0;
    out[0] = 0xEE;
    TEST_ASSERT_EQUAL_INT(1, port->capture_value(NULL, 0, 0x20220200,
                                                 ND_EVENT_MODE_START, NULL,
                                                 out, 123));
    TEST_ASSERT_EQUAL_HEX8(0, out[0]);
}

static void test_capture_value_invisible_end_mode_keeps_bytes(void)
{
    uint8_t out[8];
    const nd_event_data_port_t *port = nd_event_data_port();

    memset(out, 0xEE, sizeof(out));
    visible_ret = 0;
    format_ret = 5;
    TEST_ASSERT_EQUAL_INT(5, port->capture_value(NULL, 0, 0x20220200,
                                                 ND_EVENT_MODE_END, NULL, out,
                                                 sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8(0xEE, out[0]);

    nd_size_ret = 0;
    TEST_ASSERT_EQUAL_INT(1, port->capture_value(NULL, 0, 0x20220200,
                                                 ND_EVENT_MODE_END, NULL, out,
                                                 sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8(0xEE, out[0]);
}

static void test_capture_value_invisible_start_mode_fills_ff(void)
{
    uint8_t out[8] = {0};
    const nd_event_data_port_t *port = nd_event_data_port();

    visible_ret = 0;
    format_ret = 5;
    TEST_ASSERT_EQUAL_INT(5, port->capture_value(NULL, 0, 0x20220200,
                                                 ND_EVENT_MODE_START, NULL,
                                                 out, sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8(0xFF, out[0]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, out[4]);

    nd_size_ret = 0;
    out[0] = 0xEE;
    TEST_ASSERT_EQUAL_INT(1, port->capture_value(NULL, 0, 0x20220200,
                                                 ND_EVENT_MODE_START, NULL,
                                                 out, sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8(0, out[0]);
}

static void test_sequence_next_minute_uses_ram(void)
{
    uint8_t out[4] = {0};
    uint32_t expected = 0x11223344;
    uint8_t expected_bytes[4];
    const nd_event_data_port_t *port = nd_event_data_port();

    info_out.sequence_index = MinuteFreeze1_seq;
    mem_swap_cpy(expected_bytes, &expected, 4);
    TEST_ASSERT_EQUAL_INT(0, port->sequence_next(NULL, 0, out));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected_bytes, out, 4);
    TEST_ASSERT_EQUAL_HEX32(0x11223345, sequence_ram[0]);
}

static void test_sequence_next_parameter_round_trip(void)
{
    uint8_t out[4] = {0};
    uint32_t expected = 0x55667788;
    uint8_t expected_bytes[4];
    const nd_event_data_port_t *port = nd_event_data_port();

    mem_swap_cpy(expected_bytes, &expected, 4);
    TEST_ASSERT_EQUAL_INT(0, port->sequence_next(NULL, 0, out));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected_bytes, out, 4);
    TEST_ASSERT_EQUAL_HEX32(0x55667789, sequence_written);
}

static void test_report_committed_start_and_end(void)
{
    const nd_event_data_port_t *port = nd_event_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->report_committed(NULL, 0));
    TEST_ASSERT_EQUAL_INT(1, report_645_calls);
    TEST_ASSERT_EQUAL_HEX32(0x30220200, report_645_oad);
    TEST_ASSERT_EQUAL_INT(1, report_3320_calls);
    TEST_ASSERT_EQUAL_HEX32(0x30220200 | (1u << 13), report_3320_oad);

    catalog_map_mode[0] = ND_EVENT_MODE_END;
    TEST_ASSERT_EQUAL_INT(0, port->report_committed(NULL, 0));
    TEST_ASSERT_EQUAL_INT(1, report_645_calls);
    TEST_ASSERT_EQUAL_HEX32(0x30220200 | (4u << 13), report_3320_oad);
}


static void test_record_id_from_oad_and_clear_info(void)
{
    uint16_t record_id = 0xFFFF;
    nd_event_clear_info_t info;
    const nd_event_data_port_t *port = nd_event_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->record_id_from_oad(NULL, 0x30220201,
                                                      &record_id));
    TEST_ASSERT_EQUAL_UINT16(0, record_id);
    TEST_ASSERT_EQUAL_INT(0, port->record_id_from_oad(NULL, 0x50022200,
                                                      &record_id));
    TEST_ASSERT_EQUAL_UINT16(MinuteFreeze2, record_id);
    TEST_ASSERT_EQUAL_INT(-1, port->record_id_from_oad(NULL, 0x99999999,
                                                       &record_id));

    info_out.acc_time = &sequence_written;
    TEST_ASSERT_EQUAL_INT(0, port->clear_info(NULL, 0, &info));
    TEST_ASSERT_EQUAL_HEX32(0x01020304, info.save_index);
    TEST_ASSERT_EQUAL_UINT32(42, info.sequence_index);
    TEST_ASSERT_EQUAL_PTR(&sequence_written, info.acc_time);
    TEST_ASSERT_EQUAL_UINT8(1, info.event_class);

    TEST_ASSERT_EQUAL_INT(0, port->clear_info(NULL, MinuteFreeze1, &info));
    TEST_ASSERT_EQUAL_UINT8(0, info.event_class);
}

static void test_report_switch_cleared_sets_bit(void)
{
    uint32_t *state;
    const nd_event_data_port_t *port = nd_event_data_port();

    state = nd_mb_report_2015_state_ptr(NULL);
    state[0] = 0xFFFFFFFFu;
    TEST_ASSERT_EQUAL_INT(0, port->report_switch_cleared(NULL, SwitchOffS));
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFu & ~RPT_2015_SWITCH_OFF_SUCCEES,
                            state[0]);
}

static void test_close_payload_layout(void)
{
    struct tm when;
    uint8_t out[20] = {0};
    const nd_event_data_port_t *port = nd_event_data_port();

    memset(&when, 0, sizeof(when));
    TEST_ASSERT_EQUAL_INT(13, port->close_payload(NULL, &when, out,
                                                  sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8(0x20, out[0]);
    TEST_ASSERT_EQUAL_HEX8(0x20, out[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02, out[2]);
    TEST_ASSERT_EQUAL_HEX8(0x00, out[3]);
    TEST_ASSERT_EQUAL_HEX8(8, out[4]);
    TEST_ASSERT_EQUAL_HEX8(0x1C, out[5]);
    TEST_ASSERT_EQUAL_HEX8(0x46, out[6]);
    TEST_ASSERT_EQUAL_HEX8(0x40, out[12]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_record_mode_and_slot);
    RUN_TEST(test_capture_list_copies_count_and_keys);
    RUN_TEST(test_capture_value_uses_payload_match);
    RUN_TEST(test_capture_value_encodes_and_converts);
    RUN_TEST(test_capture_value_invisible_end_mode_keeps_bytes);
    RUN_TEST(test_capture_value_invisible_start_mode_fills_ff);
    RUN_TEST(test_sequence_next_minute_uses_ram);
    RUN_TEST(test_sequence_next_parameter_round_trip);
    RUN_TEST(test_report_committed_start_and_end);
    RUN_TEST(test_record_id_from_oad_and_clear_info);
    RUN_TEST(test_report_switch_cleared_sets_bit);
    RUN_TEST(test_close_payload_layout);
    return UNITY_END();
}
