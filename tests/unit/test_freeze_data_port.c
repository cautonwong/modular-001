#include "unity.h"

#include <string.h>
#include <time.h>

#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/port.h"

static uint32_t record_info_oad;
static uint16_t supply_flag;
static int supply_calls;
static int supply_flash_calls;
static uint32_t supply_size;
static uint32_t supply_depth;
static uint32_t capture_id_size;
static int capture_size_ret;
static uint32_t last_record_oad;
static uint32_t last_capture_oad;
static uint8_t last_last_no;
static uint16_t last_bufsize;
static uint16_t record_create_id;
static uint8_t record_create_payload[20];
static int record_create_payload_valid;
static uint32_t last_param_addr;
static uint32_t last_param_len;
static uint32_t param_addrs[4];
static int param_calls;

int get_record_id_info(void *instance, uint32_t oad,
                       struct record_storage_id_info_t *info)
{
    (void)instance;
    record_info_oad = oad;
    memset(info, 0, sizeof(*info));
    info->save_index = 0x01020304;
    info->sequence_index = 0x05060708;
    info->capture_index = 0x090A0B0C;
    info->depth_index = 0x0D0E0F10;
    return 1;
}

int16_t supply_event_info(void *instance, uint16_t event_flag, uint32_t *addr,
                          uint32_t *size, uint32_t *depth)
{
    (void)instance;
    (void)addr;
    supply_calls++;
    supply_flag = event_flag;
    supply_size = 8192;
    supply_depth = 2;
    if (size != NULL) {
        *size = supply_size;
    }
    if (depth != NULL) {
        *depth = supply_depth;
    }
    return 1;
}

int16_t supply_event_flash_2_info(void *instance, uint16_t event_flag,
                                  uint32_t *addr, uint32_t *size,
                                  uint32_t *depth)
{
    (void)instance;
    (void)addr;
    supply_flash_calls++;
    supply_flag = event_flag;
    supply_size = 16384;
    supply_depth = 3;
    if (size != NULL) {
        *size = supply_size;
    }
    if (depth != NULL) {
        *depth = supply_depth;
    }
    return 1;
}

int16_t nd_size(void *instance, uint8_t *buf, uint32_t id)
{
    (void)instance;
    (void)buf;
    (void)id;
    return (int16_t)capture_id_size;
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
    TEST_ASSERT_EQUAL(RFC_GET_STORE_LEN, mode);
    return capture_size_ret;
}

int recv_record_process(void *instance, uint16_t record_id, uint8_t *payload)
{
    (void)instance;
    record_create_id = record_id;
    record_create_payload_valid = payload != NULL;
    if (payload != NULL) {
        memcpy(record_create_payload, payload, sizeof(record_create_payload));
    }
    return 1;
}

void rtc_format_change_from_tm(struct tm *time, uint8_t *p)
{
    (void)time;
    p[0] = 0x30;
    p[1] = 0x31;
    p[2] = 0x32;
    p[3] = 0x33;
    p[4] = 0x34;
    p[5] = 0x35;
    p[6] = 0x36;
}

int stategrid_dl698_read_record_data(void *instance, uint8_t *buf,
                                       uint32_t Record_oad,
                                       uint32_t capture_oad, uint8_t last_no,
                                       uint16_t bufsize)
{
    (void)instance;
    last_record_oad = Record_oad;
    last_capture_oad = capture_oad;
    last_last_no = last_no;
    last_bufsize = bufsize;
    buf[0] = 0;
    buf[1] = 0;
    buf[2] = 0x00;
    buf[3] = 0x00;
    buf[4] = 0x01;
    buf[5] = 0x02;
    return 10;
}

uint32_t dt_buf_to_second(uint8_t *dt)
{
    return (uint32_t)dt[0] + 1000u;
}

int16_t nd_get_index_port(void *port, uint32_t index,
                          uint8_t *buf, uint16_t length)
{
    (void)port;
    last_param_addr = index;
    last_param_len = length;
    if (param_calls < (int)(sizeof(param_addrs) / sizeof(param_addrs[0]))) {
        param_addrs[param_calls] = index;
    }
    param_calls++;
    if (length > 0 && buf != NULL) {
        buf[0] = (uint8_t)(((index & 0xFFFFu) == BeforSetT_Time) ? 0x11
                                                               : 0x22);
    }
    return (int16_t)length;
}

void setUp(void)
{
    record_info_oad = 0;
    supply_flag = 0;
    supply_calls = 0;
    supply_flash_calls = 0;
    supply_size = 0;
    supply_depth = 0;
    capture_id_size = 5;
    capture_size_ret = 6;
    last_record_oad = 0;
    last_capture_oad = 0;
    last_last_no = 0;
    last_bufsize = 0;
    record_create_id = 0;
    record_create_payload_valid = 0;
    memset(record_create_payload, 0, sizeof(record_create_payload));
    last_param_addr = 0;
    last_param_len = 0;
    memset(param_addrs, 0, sizeof(param_addrs));
    param_calls = 0;
}

void tearDown(void)
{
}

static void test_minute_record_info_uses_own_area(void)
{
    nd_freeze_record_info_t info;
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->record_info(NULL,
                                               (nd_freeze_key_t){ ND_FREEZE_MINUTE, 3 },
                                               &info));
    TEST_ASSERT_EQUAL_HEX32(0x50026200, record_info_oad);
    TEST_ASSERT_EQUAL_UINT32(0x01020304, info.save_index);
    TEST_ASSERT_EQUAL_UINT32(0x05060708, info.sequence_index);
    TEST_ASSERT_EQUAL_UINT32(0x090A0B0C, info.capture_index);
    TEST_ASSERT_EQUAL_UINT32(0x0D0E0F10, info.depth_index);
    TEST_ASSERT_EQUAL_UINT32(406u * 4096u, info.area_bytes);
    TEST_ASSERT_EQUAL_UINT32(0, info.default_depth);
    TEST_ASSERT_EQUAL_UINT8(1, info.on_flash);
    TEST_ASSERT_EQUAL_INT(0, supply_calls);
    TEST_ASSERT_EQUAL_INT(0, supply_flash_calls);
}

static void test_flash_and_eeprom_areas_come_from_supply(void)
{
    nd_freeze_record_info_t info;
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->record_info(NULL,
                                               (nd_freeze_key_t){ ND_FREEZE_HOUR, 0 },
                                               &info));
    TEST_ASSERT_EQUAL_HEX32(0x50030200, record_info_oad);
    TEST_ASSERT_EQUAL_UINT32(16384, info.area_bytes);
    TEST_ASSERT_EQUAL_UINT32(3, info.default_depth);
    TEST_ASSERT_EQUAL_UINT8(1, info.on_flash);
    TEST_ASSERT_EQUAL_INT(1, supply_flash_calls);
    TEST_ASSERT_EQUAL_HEX16(0x0304, supply_flag);

    TEST_ASSERT_EQUAL_INT(0, port->record_info(NULL,
                                               (nd_freeze_key_t){ ND_FREEZE_BILL, 0 },
                                               &info));
    TEST_ASSERT_EQUAL_HEX32(0x50050200, record_info_oad);
    TEST_ASSERT_EQUAL_UINT32(8192, info.area_bytes);
    TEST_ASSERT_EQUAL_UINT32(2, info.default_depth);
    TEST_ASSERT_EQUAL_UINT8(0, info.on_flash);
    TEST_ASSERT_EQUAL_INT(1, supply_calls);
}

static void test_capture_bytes_filters_scheme_and_sums(void)
{
    static const uint8_t capture[] = {
        3,
        0x00, 0x20, 0x00, 0x01, /* scheme 0 */
        0x00, 0x20, 0x20, 0x01, /* scheme 1 */
        0x00, 0x20, 0x20, 0x02, /* scheme 1 */
    };
    uint32_t out = 0;
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->capture_bytes(NULL, 1, capture, &out));
    TEST_ASSERT_EQUAL_UINT32(5 + 5 + 6 + 6, out);

    capture_id_size = 0;
    TEST_ASSERT_EQUAL_INT(0, port->capture_bytes(NULL, 1, capture, &out));
    TEST_ASSERT_EQUAL_UINT32(5 + 5 + 1 + 1, out);
}

static void test_record_create_builds_timestamp_payload(void)
{
    struct tm when;
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    memset(&when, 0, sizeof(when));
    TEST_ASSERT_EQUAL_INT(0, port->record_create(NULL,
                                                 (nd_freeze_key_t){ ND_FREEZE_DAY, 0 },
                                                 &when));
    TEST_ASSERT_EQUAL_HEX16(DayFreeze, record_create_id);
    TEST_ASSERT_EQUAL_UINT8(1, record_create_payload_valid);
    TEST_ASSERT_EQUAL_HEX8(0x20, record_create_payload[0]);
    TEST_ASSERT_EQUAL_HEX8(0x21, record_create_payload[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02, record_create_payload[2]);
    TEST_ASSERT_EQUAL_HEX8(0x00, record_create_payload[3]);
    TEST_ASSERT_EQUAL_HEX8(8, record_create_payload[4]);
    TEST_ASSERT_EQUAL_HEX8(0x1C, record_create_payload[5]);
    TEST_ASSERT_EQUAL_HEX8(0x36, record_create_payload[6]);
    TEST_ASSERT_EQUAL_HEX8(0x30, record_create_payload[12]);

    TEST_ASSERT_EQUAL_INT(0, port->record_create(NULL,
                                                 (nd_freeze_key_t){ ND_FREEZE_INSTANT, 0 },
                                                 &when));
    TEST_ASSERT_EQUAL_HEX16(InstantFreeze, record_create_id);
    TEST_ASSERT_EQUAL_HEX8(0x36, record_create_payload[6]);
    TEST_ASSERT_EQUAL_HEX8(0x00, record_create_payload[12]);
}

static void test_record_create_without_time_passes_null(void)
{
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->record_create(NULL,
                                                 (nd_freeze_key_t){ ND_FREEZE_BILL, 0 },
                                                 NULL));
    TEST_ASSERT_EQUAL_HEX16(BillFreeze, record_create_id);
    TEST_ASSERT_EQUAL_UINT8(0, record_create_payload_valid);
}

static void test_last_sequence_reads_record_head(void)
{
    uint32_t out = 0;
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->last_sequence(NULL, 2, &out));
    TEST_ASSERT_EQUAL_HEX32(0x50020200, last_record_oad);
    TEST_ASSERT_EQUAL_HEX32(0x20234200, last_capture_oad);
    TEST_ASSERT_EQUAL_UINT8(1, last_last_no);
    TEST_ASSERT_EQUAL_UINT16(20, last_bufsize);
    TEST_ASSERT_EQUAL_HEX32(0x00000102, out);
}

static void test_time_change_markers_read_both_parameters(void)
{
    uint32_t before = 0, after = 0;
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    TEST_ASSERT_EQUAL_INT(0, port->time_change_markers(NULL, &before, &after));
    TEST_ASSERT_EQUAL_INT(2, param_calls);
    TEST_ASSERT_EQUAL_UINT32(BeforSetT_Time, param_addrs[0] & 0xFFFFu);
    TEST_ASSERT_EQUAL_UINT32(AfterSetT_Time, param_addrs[1] & 0xFFFFu);
    TEST_ASSERT_EQUAL_UINT32(7, last_param_len);
    TEST_ASSERT_EQUAL_UINT32(0x11 + 1000, before);
    TEST_ASSERT_EQUAL_UINT32(0x22 + 1000, after);
}

static void test_unknown_freeze_kind_is_rejected(void)
{
    nd_freeze_record_info_t info;
    const nd_freeze_data_port_t *port = nd_freeze_data_port();

    TEST_ASSERT_EQUAL_INT(-1, port->record_info(NULL,
                                                (nd_freeze_key_t){ 9, 0 },
                                                &info));
    TEST_ASSERT_EQUAL_HEX32(0, record_info_oad);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_minute_record_info_uses_own_area);
    RUN_TEST(test_flash_and_eeprom_areas_come_from_supply);
    RUN_TEST(test_capture_bytes_filters_scheme_and_sums);
    RUN_TEST(test_record_create_builds_timestamp_payload);
    RUN_TEST(test_record_create_without_time_passes_null);
    RUN_TEST(test_last_sequence_reads_record_head);
    RUN_TEST(test_time_change_markers_read_both_parameters);
    RUN_TEST(test_unknown_freeze_kind_is_rejected);
    return UNITY_END();
}
