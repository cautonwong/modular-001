#include "unity.h"

#include <stdint.h>
#include <string.h>
#include <time.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"

static struct mbase_control_block_t fake_mb;
static uint8_t fake_ctx[64];
static uint8_t fake_mem[65536];
static uint8_t fake_scratch[2048];
static struct tm fake_time;
static stg698_connect_t fake_profile_connect;
static int record_event_calls;
static int write_rtc_calls;
static int disconnect_calls;
static uint32_t last_write_addr;
static uint16_t last_write_len;

struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    (void)instance;
    return &fake_mb;
}

int nd_mb_valid(void *instance)
{
    (void)instance;
    return 1;
}

int nd_mb_get_valid(void *instance)
{
    (void)instance;
    return 1;
}

int32_t nd_mb_get_current_connect_channel(void *instance, uint16_t client)
{
    (void)instance;
    (void)client;
    return 0;
}

int32_t nd_mb_get_connect_status(void *instance, uint16_t channel,
                                 uint16_t client)
{
    (void)instance;
    (void)channel;
    (void)client;
    return 0;
}

int32_t nd_mb_get_esam_connect_timeout(void *instance, uint16_t channel,
                                       uint16_t client)
{
    (void)instance;
    (void)channel;
    (void)client;
    return 0;
}

static uint32_t fake_key(uint32_t addr)
{
    return addr & 0xFFFFu;
}

int16_t nd_get_index_port(void *ctx, uint32_t index, uint8_t *buf,
                          uint16_t size)
{
    uint32_t key = fake_key(index);
    (void)ctx;
    if (key > sizeof(fake_mem) - size) {
        return -1;
    }
    if (buf != NULL && size > 0u) {
        memcpy(buf, &fake_mem[key], size);
    }
    return (int16_t)size;
}

int16_t nd_set_index_port(void *ctx, uint32_t index, uint8_t *buf,
                          uint16_t size)
{
    uint32_t key = fake_key(index);
    (void)ctx;
    last_write_addr = index;
    last_write_len = size;
    if (key > sizeof(fake_mem) - size) {
        return -1;
    }
    if (buf != NULL && size > 0u) {
        memcpy(&fake_mem[key], buf, size);
    }
    return (int16_t)size;
}

int16_t nd_get_offset_port(void *ctx, uint32_t offset, uint8_t *buf,
                           uint16_t len)
{
    return nd_get_index_port(ctx, offset, buf, len);
}

int16_t nd_set_offset_port(void *ctx, uint32_t offset, uint8_t *buf,
                           uint16_t len)
{
    return nd_set_index_port(ctx, offset, buf, len);
}

uint8_t *nd_sg_profile_scratch(void *ctx)
{
    (void)ctx;
    return fake_scratch;
}

const struct tm *nd_sg_profile_time(const stategrid_context_t *ctx)
{
    (void)ctx;
    return &fake_time;
}

struct tm *nd_sg_profile_time_mut(stategrid_context_t *ctx)
{
    (void)ctx;
    return &fake_time;
}

stg698_connect_t nd_sg_profile_connect(const stategrid_context_t *ctx)
{
    (void)ctx;
    return fake_profile_connect;
}

stg698_connect_t stategrid_698_default_connect(uint8_t channel)
{
    stg698_connect_t out;

    memset(&out, 0, sizeof(out));
    out.pro_ver = (uint16_t)(0x100u + channel);
    out.client_apdu_size = 0x0200u;
    out.connect_mode = 2;
    out.connect_time = 4;
    return out;
}

void *nd_sg_profile_report_ctx(const stategrid_context_t *ctx)
{
    (void)ctx;
    return NULL;
}

void *nd_sg_profile_demand(const stategrid_context_t *ctx)
{
    (void)ctx;
    return NULL;
}

static uint8_t bcd_decode(uint8_t v)
{
    return (uint8_t)(((v >> 4) * 10u) + (v & 0x0Fu));
}

uint8_t read_mcu_rtc(uint8_t addr, struct tm *time)
{
    (void)addr;
    if (time != NULL) {
        *time = fake_time;
    }
    return 0;
}

uint8_t write_mcu_rtc(uint8_t addr, uint8_t *buf, uint16_t len)
{
    (void)addr;
    write_rtc_calls++;
    if (buf != NULL && len >= 7u) {
        fake_time.tm_sec = bcd_decode(buf[0]);
        fake_time.tm_min = bcd_decode(buf[1]);
        fake_time.tm_hour = bcd_decode(buf[2]);
        fake_time.tm_mday = bcd_decode(buf[3]);
        fake_time.tm_mon = (int)bcd_decode(buf[4]) - 1;
        fake_time.tm_year = (int)bcd_decode(buf[5]) + 100;
    }
    return 0;
}

void rtc_get_from_tm(void *instance, uint8_t *p)
{
    uint32_t year = (uint32_t)(fake_time.tm_year + 1900);

    (void)instance;
    p[0] = (uint8_t)fake_time.tm_sec;
    p[1] = (uint8_t)fake_time.tm_min;
    p[2] = (uint8_t)fake_time.tm_hour;
    p[3] = (uint8_t)fake_time.tm_mday;
    p[4] = (uint8_t)(fake_time.tm_mon + 1);
    memcpy(p + 5, &year, 2);
}

void opreate_second_pluse(uint8_t mode)
{
    (void)mode;
}

void save_relay_state(stategrid_context_t *instance)
{
    (void)instance;
}

int stategrid_dl698_disconnect(void *instance, uint8_t client,
                               uint8_t channel)
{
    (void)instance;
    (void)client;
    (void)channel;
    disconnect_calls++;
    return 0;
}

int stategrid_dl698_disconnect_all_channel(void *instance, uint8_t client)
{
    (void)instance;
    (void)client;
    disconnect_calls++;
    return 0;
}

int read_esam_data(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    uint16_t i;

    (void)instance;
    (void)addr;
    for (i = 0; i < len; i++) {
        buf[i] = (uint8_t)(0x40u + i);
    }
    return (int)len;
}

int write_esam(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    (void)instance;
    (void)addr;
    (void)buf;
    (void)len;
    return 0;
}

int read_esam_no(void *instance, uint8_t *esam_info, uint16_t capacity)
{
    (void)instance;
    memset(esam_info, 0x11, capacity);
    return 0;
}

int read_esam_info(void *instance, uint8_t *esam_info, uint16_t capacity,
                   uint8_t index)
{
    uint16_t i;

    (void)instance;
    for (i = 0; i < capacity; i++) {
        esam_info[i] = (uint8_t)(index + i);
    }
    return 16;
}

int esam_key_updata(void *instance, uint8_t *buf, uint16_t len)
{
    (void)instance;
    (void)buf;
    return (int)len;
}

uint8_t get_key_status(void *instance)
{
    (void)instance;
    return 1;
}

uint16_t software_esam_check(void *instance, uint8_t *key, uint8_t *rn,
                             uint8_t *data, uint8_t p2, uint16_t datalen,
                             uint8_t *outbuf)
{
    (void)instance;
    (void)key;
    (void)rn;
    (void)data;
    (void)p2;
    (void)datalen;
    (void)outbuf;
    return 0;
}

unsigned short display_oad_to_id(unsigned char *oad, unsigned char *oad_son,
                                 unsigned char sequ, unsigned char len)
{
    (void)oad;
    (void)oad_son;
    (void)sequ;
    (void)len;
    return 0x1234u;
}

uint8_t display_id_to_oad(unsigned short id, unsigned char *oad)
{
    memset(oad, 0, 4);
    oad[0] = (uint8_t)(id >> 8);
    return 5;
}

void record_event_no_mesg_pro(void *instance, void *task, uint16_t id,
                              uint8_t *payload, int mode)
{
    (void)instance;
    (void)task;
    (void)id;
    (void)payload;
    (void)mode;
    record_event_calls++;
}

void send_event_mesg_pro(void *instance, void *task, uint16_t id,
                         uint8_t *payload, int mode)
{
    (void)instance;
    (void)task;
    (void)id;
    (void)payload;
    (void)mode;
    record_event_calls++;
}

int modify_capture_clr_pro(void *instance, uint32_t oad)
{
    (void)instance;
    (void)oad;
    return 0;
}

int nd_freeze_record_size_sectors(void *instance, nd_freeze_key_t key,
                                  uint8_t *capture, uint8_t *depth)
{
    (void)instance;
    (void)key;
    (void)capture;
    (void)depth;
    return 1;
}

int event_record_size_sectors(void *instance, uint8_t *capture,
                              uint32_t oad)
{
    (void)instance;
    (void)capture;
    (void)oad;
    return 1;
}

unsigned long GetTotalMin(unsigned char *addr)
{
    (void)addr;
    return 0;
}

int para_init(void *instance)
{
    (void)instance;
    return 0;
}

int meter_clr(void *instance)
{
    (void)instance;
    return 1;
}

int event_clr(void *instance)
{
    (void)instance;
    return 0;
}

int clr_record(void *instance, uint32_t oad)
{
    (void)instance;
    (void)oad;
    return 0;
}

int record_rollback_after_set_time(void *instance, uint8_t finish_check)
{
    (void)instance;
    (void)finish_check;
    return 0;
}

int clr_last_bill_time(void *instance, uint32_t id)
{
    (void)instance;
    (void)id;
    return 0;
}

void write_powerdown_time(void *instance)
{
    (void)instance;
}

void stategrid_event_out_check(void *instance)
{
    (void)instance;
}

uint8_t stategrid_report_3320_list_confirmed_all_channel(void *instance,
                                                         uint32_t oad)
{
    (void)instance;
    (void)oad;
    return 0;
}

void report_2015mode_set_from_698(void *instance)
{
    (void)instance;
}

uint8_t report_stat_reset_from_698(void *instance, uint32_t state)
{
    (void)instance;
    (void)state;
    return 0;
}

int nd_sg698_dispatch(void *ctx, const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp)
{
    (void)ctx;
    (void)rsp;
    if (req->oid == 0x00FFu) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    return 0;
}

int nd_sg698_read_oad(void *ctx, uint32_t oad, uint8_t *buf,
                      uint16_t capacity)
{
    (void)ctx;
    (void)oad;
    memset(buf, 0, capacity);
    return 0;
}

uint32_t nd_mb_offset_active_energy_cal_word(void)
{
    return nd_mbase_offset_active_energy_cal_word();
}

uint32_t nd_mb_offset_baut_plc(void)
{
    return nd_mbase_offset_Baut_plc();
}

uint32_t nd_mb_offset_baut_rs485(void)
{
    return nd_mbase_offset_Baut_rs485();
}

uint32_t nd_mb_offset_factor_mode(void)
{
    return nd_mbase_offset_factor_mode();
}

uint32_t nd_mb_offset_lcd_autodis_keep_sec(void)
{
    return nd_mbase_offset_lcd_autodis_keep_sec();
}

uint32_t nd_mb_offset_lcd_autodis_list_num(void)
{
    return nd_mbase_offset_lcd_autodis_list_num();
}

uint32_t nd_mb_offset_lcd_keydis_keep_sec(void)
{
    return nd_mbase_offset_lcd_keydis_keep_sec();
}

uint32_t nd_mb_offset_lcd_keydis_list_num(void)
{
    return nd_mbase_offset_lcd_keydis_list_num();
}

uint32_t nd_mb_offset_lcd_poweron_all_dis_time(void)
{
    return nd_mbase_offset_lcd_poweron_all_dis_time();
}

uint32_t nd_mb_offset_limit_t_max(void)
{
    return nd_mbase_offset_Limit_T_Max();
}

uint32_t nd_mb_offset_limit_t_min(void)
{
    return nd_mbase_offset_Limit_T_Min();
}

uint32_t nd_mb_offset_meter_no(void)
{
    return nd_mbase_offset_meterNo();
}

uint32_t nd_mb_offset_over_current_threshold(void)
{
    return nd_mbase_offset_OverCurrent_threshold();
}

uint32_t nd_mb_offset_report_2015mode(void)
{
    return nd_mbase_offset_report_2015mode();
}

uint32_t nd_mb_offset_tsa(void)
{
    return nd_mbase_offset_tsa();
}

uint32_t nd_mb_offset_zero_line_errs_duration_para(void)
{
    return nd_mbase_offset_ZeroLineErrS_duration_para();
}

void setUp(void)
{
    memset(&fake_mb, 0, sizeof(fake_mb));
    memset(fake_ctx, 0, sizeof(fake_ctx));
    memset(fake_mem, 0, sizeof(fake_mem));
    memset(fake_scratch, 0, sizeof(fake_scratch));
    memset(&fake_time, 0, sizeof(fake_time));
    memset(&fake_profile_connect, 0, sizeof(fake_profile_connect));
    fake_profile_connect.pro_ver = 0x1234u;
    fake_profile_connect.client_apdu_size = 0x0080u;
    fake_profile_connect.connect_time = 0x11223344u;
    fake_profile_connect.connect_mode = 1;
    record_event_calls = 0;
    write_rtc_calls = 0;
    disconnect_calls = 0;
    last_write_addr = 0;
    last_write_len = 0;
    fake_time.tm_year = 121;
    fake_time.tm_mon = 4;
    fake_time.tm_mday = 1;
}

void tearDown(void)
{
}

static void make_req(nd_dl698_object_req_t *req, uint32_t oad, uint8_t access)
{
    memset(req, 0, sizeof(*req));
    req->oad = oad;
    req->oid = (uint16_t)(oad >> 16);
    req->access = access;
    req->ca = 0xFF;
}

static int call_other_get(uint16_t src, uint32_t oad, uint8_t *buf,
                          uint16_t cap)
{
    nd_obj_row_t row;
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    int ret;

    memset(&row, 0, sizeof(row));
    row.src_a = src;
    row.dar = DAR_OBJECT_UNDEF;
    make_req(&req, oad, ND_DL698_ACCESS_GET);
    memset(&rsp, 0, sizeof(rsp));
    rsp.data = buf;
    rsp.capacity = cap;
    rsp.req = &req;
    ret = nd_obj_get_other(fake_ctx, &row, &req, &rsp);
    return ret;
}

static void test_f100_get_all_esam_sources(void)
{
    uint8_t buf[128];
    const struct {
        uint16_t src;
        uint8_t attr;
        int expect;
    } cases[] = {
        { ND_OBJ_SRC_ESAM_SERIAL, 0x02, 10 },
        { ND_OBJ_SRC_ESAM_VERSION, 0x03, 7 },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_KEY_VER, 0x04, 18 },
        { ND_OBJ_SRC_SESSION_TIMEOUT, 0x05, 5 },
        { ND_OBJ_SRC_SESSION_REMAINING, 0x06, 5 },
        { ND_OBJ_SRC_SESSION_COUNTERS, 0x07, 17 },
        { ND_OBJ_SRC_PARAM_IR_AUTHEN_TIME, 0x0E, 5 },
        { ND_OBJ_SRC_IR_AUTH_REMAINING, 0x0F, 5 },
        { ND_OBJ_SRC_AUTH_ON, 0x11, 2 },
        { ND_OBJ_SRC_TERMINAL_ADDR, 0x12, 10 },
        { ND_OBJ_SRC_BCAST_COUNTER, 0x13, 5 },
        { ND_OBJ_SRC_TERM_SESSION_COUNTER, 0x14, 5 },
        { ND_OBJ_SRC_TERM_SESSION_TIME, 0x15, 10 },
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        uint32_t oad = ((uint32_t)0xF100u << 16)
                       | ((uint32_t)cases[i].attr << 8);
        int ret;

        memset(buf, 0, sizeof(buf));
        ret = call_other_get(cases[i].src, oad, buf, sizeof(buf));
        TEST_ASSERT_EQUAL_INT_MESSAGE(cases[i].expect, ret, "F100 GET");
        ret = call_other_get(cases[i].src,
                             ((uint32_t)0xF100u << 16)
                                 | ((uint32_t)(cases[i].attr ^ 0x01u) << 8),
                             buf, sizeof(buf));
        TEST_ASSERT_EQUAL_INT(-DAR_OBJECT_NOT_EXIST, ret);
    }
    memset(buf, 0, sizeof(buf));
    TEST_ASSERT_EQUAL_INT(5, call_other_get(ND_OBJ_SRC_TERM_SESSION_TIME,
                                            0xF1001501u, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_INT(5, call_other_get(ND_OBJ_SRC_TERM_SESSION_TIME,
                                            0xF1001502u, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_INT(-DAR_OTHERS_ERROR,
                          call_other_get(ND_OBJ_SRC_TERM_SESSION_TIME,
                                         0xF1001503u, buf, sizeof(buf)));
}

static void test_4400_connect_get(void)
{
    nd_obj_row_t row;
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    uint8_t buf[128];
    int ret;

    memset(&fake_mb, 0, sizeof(fake_mb));
    nd_mbase_connect_timeout(&fake_mb)[0][0] = 1;
    nd_mbase_clientaddr(&fake_mb)[0] = 7;
    row.src_a = ND_OBJ_SRC_CONNECT;
    row.index = 0;
    row.dar = DAR_OBJECT_UNDEF;
    make_req(&req, 0x44000200u, ND_DL698_ACCESS_GET);
    req.channel = 0;
    req.ca = 0x10;
    memset(&rsp, 0, sizeof(rsp));
    rsp.data = buf;
    rsp.capacity = sizeof(buf);
    rsp.req = &req;
    ret = nd_obj_get_parameter(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(48, ret);
    TEST_ASSERT_EQUAL_HEX8(TYPE_structure, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(7, buf[1]);

    row.src_a = ND_OBJ_SRC_CONNECT_CLIENT_APDU;
    row.index = 2;
    memset(&rsp, 0, sizeof(rsp));
    rsp.data = buf;
    rsp.capacity = sizeof(buf);
    rsp.req = &req;
    ret = nd_obj_get_parameter(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(3, ret);
    TEST_ASSERT_EQUAL_HEX8(TYPE_long_unsigned, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00, buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x80, buf[2]);

    row.src_a = ND_OBJ_SRC_CONNECT_MODE;
    row.index = 0;
    memset(&rsp, 0, sizeof(rsp));
    rsp.data = buf;
    rsp.capacity = sizeof(buf);
    rsp.req = &req;
    ret = nd_obj_get_parameter(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_HEX8(TYPE_enum, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(1, buf[1]);

    row.src_a = ND_OBJ_SRC_CLIENT_ADDR;
    memset(&rsp, 0, sizeof(rsp));
    rsp.data = buf;
    rsp.capacity = sizeof(buf);
    rsp.req = &req;
    ret = nd_obj_get_parameter(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_HEX8(TYPE_unsigned, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(7, buf[1]);
}

static uint16_t build_set4_payload(uint16_t oad, uint8_t *buf)
{
    uint16_t len = 0;

    memset(buf, 0, 48);
    switch (oad) {
    case 0x4008:
        buf[0] = 0x1C;
        buf[1] = 0x07;
        buf[2] = 0xE5;
        buf[3] = 5;
        buf[4] = 1;
        len = 8;
        break;
    case 0x4009:
        buf[0] = 0x1C;
        buf[1] = 0;
        buf[2] = 0;
        buf[3] = 0;
        buf[4] = 0;
        buf[5] = 0;
        buf[6] = 0;
        buf[7] = 0xFF;
        len = 8;
        break;
    case 0x4012:
        buf[0] = TYPE_bit_string;
        buf[1] = 8;
        buf[2] = 0x5A;
        len = 3;
        break;
    case 0x4013:
        buf[0] = TYPE_unsigned;
        buf[1] = 1;
        len = 2;
        break;
    case 0x4102:
        buf[0] = TYPE_unsigned;
        buf[1] = 5;
        len = 2;
        break;
    case 0x4103:
    case 0x4104:
    case 0x4105:
    case 0x4106:
    case 0x4107:
    case 0x410B:
    case 0x4111:
    case 0x4401: {
        uint8_t slen = (oad == 0x4103 || oad == 0x410B) ? 32
                     : (oad == 0x4111) ? 16
                     : (oad == 0x4401) ? 8
                     : (oad == 0x4107) ? 4 : 6;

        buf[0] = TYPE_visible_string;
        buf[1] = slen;
        memset(buf + 2, 'A', slen);
        len = (uint16_t)(slen + 2);
        break;
    }
    case 0x4109:
        buf[0] = TYPE_double_long_unsigned;
        memset(buf + 1, 0x11, 4);
        len = 5;
        break;
    default:
        break;
    }
    return len;
}

static void test_general_set4_all_rows(void)
{
    static const struct {
        uint16_t oad;
        uint8_t atr;
        uint8_t factory;
        uint8_t flags;
    } rows[] = {
        { 0x4008, 0x02, 0, 0 }, { 0x4009, 0x02, 0, 0 },
        { 0x4012, 0x02, 0, 0 }, { 0x4013, 0x02, 0, 0 },
        { 0x401C, 0x02, 0, 1 }, { 0x401D, 0x02, 0, 1 },
        { 0x4102, 0x02, 1, 0 }, { 0x4103, 0x02, 0, 0 },
        { 0x4104, 0x02, 1, 0 }, { 0x4105, 0x02, 1, 0 },
        { 0x4106, 0x02, 1, 0 }, { 0x4106, 0x03, 0, 1 },
        { 0x4106, 0x04, 0, 1 }, { 0x4107, 0x02, 1, 0 },
        { 0x4109, 0x02, 1, 0 }, { 0x410B, 0x02, 1, 0 },
        { 0x4111, 0x02, 1, 0 }, { 0x4401, 0x02, 0, 0 },
    };
    uint8_t buf[48];
    size_t i;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        nd_dl698_object_req_t req;
        nd_dl698_object_rsp_t rsp;
        nd_obj_row_t row;
        uint32_t oad = ((uint32_t)rows[i].oad << 16)
                     | ((uint32_t)rows[i].atr << 8);
        int ret;

        memset(buf, 0, sizeof(buf));
        memset(&row, 0, sizeof(row));
        make_req(&req, oad, ND_DL698_ACCESS_SET);
        memset(&rsp, 0, sizeof(rsp));
        rsp.req = &req;
        nd_mbase_factor_mode(&fake_mb) = true;
        if (rows[i].flags & 0x01u) {
            memset(buf, 0x11, 8);
            req.data = buf;
            req.data_len = 4;
            ret = nd_obj_set_parameter(fake_ctx, &row, &req, &rsp);
            TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT, ret);
            continue;
        }
        req.data = buf;
        req.data_len = build_set4_payload(rows[i].oad, buf);
        ret = nd_obj_set_parameter(fake_ctx, &row, &req, &rsp);
        if (rows[i].atr != 0x02 || (rows[i].flags & 0x01u)) {
            TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT, ret);
            continue;
        }
        TEST_ASSERT_EQUAL_INT((int)req.data_len, ret);
        if (rows[i].factory) {
            nd_mbase_factor_mode(&fake_mb) = false;
            ret = nd_obj_set_parameter(fake_ctx, &row, &req, &rsp);
            TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT, ret);
            nd_mbase_factor_mode(&fake_mb) = true;
        }
    }
    {
        nd_dl698_object_req_t req;
        nd_dl698_object_rsp_t rsp;
        nd_obj_row_t row;
        uint8_t data[34];

        memset(data, 0, sizeof(data));
        data[0] = 0x00;
        data[1] = 32;
        nd_mbase_factor_mode(&fake_mb) = true;
        make_req(&req, 0x41030200u, ND_DL698_ACCESS_SET);
        req.data = data;
        req.data_len = 34;
        memset(&rsp, 0, sizeof(rsp));
        rsp.req = &req;
        memset(&row, 0, sizeof(row));
        TEST_ASSERT_EQUAL_INT(-DAR_TYPE_NOT_MATCH,
                              nd_obj_set_parameter(fake_ctx, &row, &req, &rsp));
    }
}

static void test_4300_set_and_action_methods(void)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_obj_row_t row;
    uint8_t buf[64];
    int ret;

    memset(&row, 0, sizeof(row));
    memset(&rsp, 0, sizeof(rsp));
    memset(buf, 0, sizeof(buf));
    nd_mbase_factor_mode(&fake_mb) = true;
    make_req(&req, 0x43000200u, ND_DL698_ACCESS_SET);
    buf[0] = TYPE_visible_string;
    buf[1] = 32;
    req.data = buf;
    req.data_len = 34;
    rsp.req = &req;
    ret = nd_obj_set_parameter(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(34, ret);

    memset(buf, 0, sizeof(buf));
    buf[0] = 0x1C;
    buf[1] = 0x07;
    buf[2] = 0xE5;
    buf[3] = 1;
    buf[4] = 1;
    make_req(&req, 0x43000400u, ND_DL698_ACCESS_SET);
    req.data = buf;
    req.data_len = 8;
    rsp.req = &req;
    ret = nd_obj_set_parameter(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(8, ret);

    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_bool;
    buf[1] = 1;
    make_req(&req, 0x43000700u, ND_DL698_ACCESS_SET);
    req.data = buf;
    req.data_len = 2;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(2,
        nd_obj_set_parameter(fake_ctx, &row, &req, &rsp));

    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_array;
    buf[1] = 1;
    buf[2] = TYPE_visible_string;
    buf[3] = 2;
    buf[4] = 'A';
    buf[5] = 'B';
    make_req(&req, 0x43000600u, ND_DL698_ACCESS_SET);
    req.data = buf;
    req.data_len = 6;
    rsp.req = &req;
    TEST_ASSERT_GREATER_THAN_INT(0,
        nd_obj_set_parameter(fake_ctx, &row, &req, &rsp));

    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_array;
    buf[1] = 1;
    buf[2] = TYPE_OAD;
    buf[3] = 0xF2;
    buf[4] = 0x01;
    buf[5] = 0x02;
    buf[6] = 0x01;
    make_req(&req, 0x43000A00u, ND_DL698_ACCESS_SET);
    req.data = buf;
    req.data_len = 7;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(7,
        nd_obj_set_parameter(fake_ctx, &row, &req, &rsp));

    /* ACTION 0x4300 methods 3, 4, 5 and 0x4000 method 127. */
    memset(buf, 0, sizeof(buf));
    make_req(&req, 0x43000300u, ND_DL698_ACCESS_ACTION);
    req.data = buf;
    req.data_len = 1;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(1,
        nd_obj_action_parameter(fake_ctx, &row, &req, &rsp));

    make_req(&req, 0x43000400u, ND_DL698_ACCESS_ACTION);
    req.data = buf;
    req.data_len = 7;
    rsp.req = &req;
    nd_mbase_factor_mode(&fake_mb) = true;
    TEST_ASSERT_EQUAL_INT(7,
        nd_obj_action_parameter(fake_ctx, &row, &req, &rsp));

    make_req(&req, 0x43000500u, ND_DL698_ACCESS_ACTION);
    req.time_tag_valid = 1;
    req.time_tag[0] = 1;
    req.data = buf;
    req.data_len = 1;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(1,
        nd_obj_action_parameter(fake_ctx, &row, &req, &rsp));

    make_req(&req, 0x40007F00u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[0] = 0x1C;
    buf[1] = 0x07;
    buf[2] = 0xE5;
    buf[3] = 5;
    buf[4] = 1;
    buf[5] = 2;
    buf[6] = 3;
    buf[7] = 4;
    req.data = buf;
    req.data_len = 8;
    req.security_choice = 1;
    req.verification_choice = AUTH_SID_MAC;
    req.sa = 1;
    rsp.req = &req;
    rsp.no_reply = 0;
    ret = nd_obj_action_parameter(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(8, ret);
    TEST_ASSERT_EQUAL_UINT8(1, rsp.no_reply);
    TEST_ASSERT_GREATER_THAN_INT(0, write_rtc_calls);

    /* 0x4000 SET time and limit attributes. */
    make_req(&req, 0x40000200u, ND_DL698_ACCESS_SET);
    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_date_time_s;
    buf[1] = 0x07; buf[2] = 0xE5;
    buf[3] = 5; buf[4] = 1;
    buf[5] = 12; buf[6] = 30; buf[7] = 0;
    req.data = buf;
    req.data_len = 8;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(8,
        nd_obj_set_parameter(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_GREATER_THAN_INT(0, write_rtc_calls);

    make_req(&req, 0x40000500u, ND_DL698_ACCESS_SET);
    memset(buf, 0, sizeof(buf));
    buf[2] = 0x11; buf[3] = 0;
    buf[5] = 0;
    buf[6] = 0x22; buf[7] = 0;
    req.data = buf;
    req.data_len = 8;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(8,
        nd_obj_set_parameter(fake_ctx, &row, &req, &rsp));

    /* 0x4300 attribute 0x0300 rewrites the six device descriptors. */
    make_req(&req, 0x43000300u, ND_DL698_ACCESS_SET);
    memset(buf, 0, sizeof(buf));
    {
        static const uint8_t lens[6] = { 4, 4, 6, 4, 6, 8 };
        uint16_t pos = 2;

        nd_mbase_factor_mode(&fake_mb) = true;
        buf[0] = TYPE_structure;
        buf[1] = 6;
        for (uint8_t i = 0; i < 6; i++) {
            buf[pos++] = TYPE_visible_string;
            buf[pos++] = lens[i];
            memset(buf + pos, (int)('A' + i), lens[i]);
            pos = (uint16_t)(pos + lens[i]);
        }
        req.data = buf;
        req.data_len = pos;
        rsp.req = &req;
        TEST_ASSERT_EQUAL_INT((int)pos,
            nd_obj_set_parameter(fake_ctx, &row, &req, &rsp));
    }
}

static void test_frozen_set_and_all_action_methods(void)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_obj_row_t row;
    uint8_t buf[64];
    int ret;

    memset(&row, 0, sizeof(row));
    memset(&rsp, 0, sizeof(rsp));
    memset(buf, 0, sizeof(buf));
    memset(&fake_mb, 0, sizeof(fake_mb));
    memset(fake_mem, 0, sizeof(fake_mem));
    row.attr = 3;
    make_req(&req, 0x50020300u, ND_DL698_ACCESS_SET);
    buf[0] = 0x01;
    buf[1] = 1;
    buf[2] = 0x02; buf[3] = 0x03; buf[4] = 0x12;
    buf[5] = 0x00; buf[6] = 0x02;
    buf[7] = 0x51;
    buf[8] = 0x00; buf[9] = 0x00; buf[10] = 0x04; buf[11] = 0x00;
    buf[12] = 0x12;
    buf[13] = 0x00; buf[14] = 0x01;
    req.data = buf;
    req.data_len = 15;
    rsp.req = &req;
    ret = nd_obj_set_frozen(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(15, ret);

    /* ACTION method 3 (instant freeze delay). */
    row.attr = 3;
    make_req(&req, 0x50000300u, ND_DL698_ACCESS_ACTION);
    buf[0] = TYPE_long_unsigned;
    buf[1] = 0;
    buf[2] = 2;
    req.data = buf;
    req.data_len = 3;
    ret = nd_obj_action_frozen(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, ret);

    /* ACTION method 4 add one capture (structure without array header). */
    row.attr = 4;
    make_req(&req, 0x50020400u, ND_DL698_ACCESS_ACTION);
    buf[0] = 0x02; buf[1] = 0x03; buf[2] = 0x12;
    buf[3] = 0x00; buf[4] = 0x03;
    buf[5] = 0x51;
    buf[6] = 0x20; buf[7] = 0x21; buf[8] = 0x82; buf[9] = 0x00;
    buf[10] = 0x12;
    buf[11] = 0x00; buf[12] = 0x01;
    req.data = buf;
    req.data_len = 13;
    ret = nd_obj_action_frozen(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(13, ret);

    /* ACTION method 5 remove one capture. */
    row.attr = 5;
    make_req(&req, 0x50020500u, ND_DL698_ACCESS_ACTION);
    buf[0] = TYPE_OAD;
    buf[1] = 0x00; buf[2] = 0x00; buf[3] = 0x04; buf[4] = 0x00;
    req.data = buf;
    req.data_len = 5;
    ret = nd_obj_action_frozen(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(5, ret);

    /* ACTION method 7 add multi. */
    row.attr = 7;
    make_req(&req, 0x50020700u, ND_DL698_ACCESS_ACTION);
    buf[0] = 0x01;
    buf[1] = 1;
    buf[2] = 0x02; buf[3] = 0x03; buf[4] = 0x12;
    buf[5] = 0x00; buf[6] = 0x04;
    buf[7] = 0x51;
    buf[8] = 0x00; buf[9] = 0x00; buf[10] = 0x04; buf[11] = 0x00;
    buf[12] = 0x12;
    buf[13] = 0x00; buf[14] = 0x01;
    req.data = buf;
    req.data_len = 15;
    ret = nd_obj_action_frozen(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(15, ret);

    /* ACTION method 8 clear all. */
    row.attr = 8;
    make_req(&req, 0x50020800u, ND_DL698_ACCESS_ACTION);
    buf[0] = TYPE_null;
    req.data = buf;
    req.data_len = 1;
    ret = nd_obj_action_frozen(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, ret);
}

static void test_f20x_f30x_and_event_methods(void)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_obj_row_t row;
    uint8_t buf[64];

    memset(&row, 0, sizeof(row));
    memset(&rsp, 0, sizeof(rsp));
    memset(&req, 0, sizeof(req));
    memset(&fake_mb, 0, sizeof(fake_mb));
    memset(fake_mem, 0, sizeof(fake_mem));

    /* F201 RS485 method 127 updates baud. */
    make_req(&req, 0xF2017F00u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[3] = 0xF2; buf[4] = 0x01; buf[5] = 0x02; buf[6] = 0x01;
    buf[8] = 10;
    buf[9] = 2; buf[10] = 8; buf[11] = 1; buf[12] = 0;
    req.data = buf;
    req.data_len = 15;
    TEST_ASSERT_EQUAL_INT(15, nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT8(10, nd_mbase_Baut_rs485(&fake_mb));
    TEST_ASSERT_EQUAL_UINT8(1, nd_mbase_baud_chg(&fake_mb));

    /* F202 method 127 always rejects the speed change. */
    make_req(&req, 0xF2027F00u, ND_DL698_ACCESS_ACTION);
    req.data = buf;
    req.data_len = 14;
    TEST_ASSERT_EQUAL_INT(-DAR_COMM_SPEED_CANNOT_CHANGE,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    /* F205 relay output method 127. */
    make_req(&req, 0xF2057F00u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[3] = 0xF2; buf[4] = 0x05; buf[5] = 0x02; buf[6] = 0x01;
    buf[8] = 1;
    req.data = buf;
    req.data_len = 9;
    TEST_ASSERT_EQUAL_INT(9, nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT8(1, nd_mbase_relay_ctl_mode(&fake_mb));

    /* F207 multi-port terminal method 127. */
    make_req(&req, 0xF2077F00u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[3] = 0xF2; buf[4] = 0x07; buf[5] = 0x02; buf[6] = 0x01;
    buf[8] = F_PortSec;
    req.data = buf;
    req.data_len = 9;
    TEST_ASSERT_EQUAL_INT(9, nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT8(F_PortSec, nd_mbase_MulPortMode(&fake_mb));

    /* F209 carrier method 128. */
    make_req(&req, 0xF2098000u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[3] = 0xF2; buf[4] = 0x09; buf[5] = 0x02; buf[6] = 0x01;
    buf[8] = 5;
    buf[9] = 2; buf[10] = 8; buf[11] = 1; buf[12] = 0;
    req.data = buf;
    req.data_len = 13;
    TEST_ASSERT_EQUAL_INT(13, nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT8(5, nd_mbase_Baut_plc(&fake_mb));
    TEST_ASSERT_EQUAL_UINT8(2, nd_mbase_baud_chg(&fake_mb));

    /* F300/F301 SET attributes 4, 3 and ACTION methods 3, 4, 6. */
    make_req(&req, 0xF3000401u, ND_DL698_ACCESS_SET);
    memset(buf, 0, sizeof(buf));
    buf[1] = 5;
    req.data = buf;
    req.data_len = 3;
    TEST_ASSERT_EQUAL_INT(2, nd_obj_set_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT8(5, nd_mbase_lcd_autodis_list_num(&fake_mb));

    make_req(&req, 0xF3010300u, ND_DL698_ACCESS_SET);
    memset(buf, 0, sizeof(buf));
    buf[2] = 5;
    req.data = buf;
    req.data_len = 3;
    TEST_ASSERT_EQUAL_INT(3, nd_obj_set_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT16(5, nd_mbase_lcd_keydis_keep_sec(&fake_mb));

    make_req(&req, 0xF3010300u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[0] = 0;
    nd_mbase_lcd_keydis_list_num(&fake_mb) = 2;
    nd_mbase_KeyPtr(&fake_mb) = 0;
    req.data = buf;
    req.data_len = 1;
    TEST_ASSERT_EQUAL_INT(1, nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT8(1, nd_mbase_KeyPtr(&fake_mb));
    make_req(&req, 0xF3010400u, ND_DL698_ACCESS_ACTION);
    buf[0] = 0;
    req.data = buf;
    req.data_len = 1;
    TEST_ASSERT_EQUAL_INT(1, nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT8(0, nd_mbase_KeyPtr(&fake_mb));

    make_req(&req, 0xF3010600u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    req.data = buf;
    req.data_len = 3;
    TEST_ASSERT_EQUAL_INT(3, nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_HEX32(0xFFFFu, nd_mbase_Page_ID(&fake_mb));

    /* Event ACTION add/delete capture list. */
    make_req(&req, 0x301B0400u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_OAD;
    buf[1] = 0x20; buf[2] = 0x21; buf[3] = 0x82; buf[4] = 0x00;
    req.data = buf;
    req.data_len = 5;
    TEST_ASSERT_EQUAL_INT(5,
        nd_obj_action_event(fake_ctx, &row, &req, &rsp));
    make_req(&req, 0x301B0500u, ND_DL698_ACCESS_ACTION);
    req.data = buf;
    req.data_len = 5;
    TEST_ASSERT_EQUAL_INT(5,
        nd_obj_action_event(fake_ctx, &row, &req, &rsp));
}

static void test_f100_action_methods(void)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_obj_row_t row;
    uint8_t buf[256];
    int ret;

    memset(&row, 0, sizeof(row));
    memset(&rsp, 0, sizeof(rsp));
    memset(buf, 0, sizeof(buf));

    /* F100 method 3 reads ESAM data and frames an octet string. */
    make_req(&req, 0xF1000300u, ND_DL698_ACCESS_ACTION);
    buf[0] = 0;
    buf[1] = 0; buf[2] = 0; buf[3] = 1; buf[4] = 2;
    buf[5] = 2;
    buf[6] = 0x00; buf[7] = 0x02;
    req.data = buf;
    req.data_len = 8;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.req = &req;
    ret = nd_obj_action_other(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(8, ret);
    TEST_ASSERT_EQUAL_HEX8(TYPE_octet_string, fake_scratch[2]);
    TEST_ASSERT_EQUAL_HEX8(2, fake_scratch[3]);
    TEST_ASSERT_EQUAL_UINT16(6, rsp.length);

    /* F100 method 5 connect failure clears the timeout row. */
    make_req(&req, 0xF1000500u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    req.data = buf;
    req.data_len = 2;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.length = 0;
    rsp.req = &req;
    ret = nd_obj_action_other(fake_ctx, &row, &req, &rsp);
    TEST_ASSERT_EQUAL_INT(1, ret);

    /* F100 method 0x0C IR authentication rejects wrong channel. */
    make_req(&req, 0xF1000C00u, ND_DL698_ACCESS_ACTION);
    req.channel = FR_698_CHL_RS485_1;
    req.ca = 0x10;
    req.data = buf;
    req.data_len = 16;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(-DAR_OTHERS_ERROR,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    /* F100 SET attribute 0x0E updates the IR auth timeout. */
    make_req(&req, 0xF1000E00u, ND_DL698_ACCESS_SET);
    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_bit_string;
    buf[1] = 0;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 6;
    req.data = buf;
    req.data_len = 5;
    TEST_ASSERT_EQUAL_INT(5, nd_obj_set_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT16(4, last_write_len);
    TEST_ASSERT_EQUAL_HEX8(6, fake_mem[IrAuthenTime + 3]);

    /* F100 protected GET attributes reject writes. */
    make_req(&req, 0xF1000200u, ND_DL698_ACCESS_SET);
    req.data = buf;
    req.data_len = 4;
    TEST_ASSERT_EQUAL_INT(-DAR_RW_REJECT,
                          nd_obj_set_other(fake_ctx, &row, &req, &rsp));
}

static void test_f100_esam_write_and_f001_f101(void)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_obj_row_t row;
    uint8_t buf[128];

    memset(&row, 0, sizeof(row));
    memset(&rsp, 0, sizeof(rsp));
    memset(fake_mem, 0, sizeof(fake_mem));

    /* F001 software comparison validates the request and rejects a bad
     * flash address (the exact path the legacy ActionFile guarded). */
    make_req(&req, 0xF0010A00u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    memset(fake_scratch, 0, sizeof(fake_scratch));
    buf[3] = 0;
    buf[7] = 0x00;
    buf[8] = 0x40;
    buf[17] = 0x00;
    buf[18] = 64;
    req.data = buf;
    req.data_len = 20;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(-DAR_OTHERS_ERROR,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    make_req(&req, 0xF0010B00u, ND_DL698_ACCESS_ACTION);
    req.data = buf;
    req.data_len = 20;
    TEST_ASSERT_EQUAL_INT(-DAR_OTHERS_ERROR,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    /* F100 method 4 ESAM write path returns the consumed input length. */
    make_req(&req, 0xF1000400u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[3] = 8;
    buf[4] = 0x40; buf[5] = 0x1C; buf[6] = 0x02; buf[7] = 0x00;
    buf[8] = 3;
    buf[9] = 0x11; buf[10] = 0x22; buf[11] = 0x33;
    buf[13] = 0; buf[14] = 0; buf[15] = 0x07; buf[16] = 0x00;
    buf[17] = 2;
    req.data = buf;
    req.data_len = 25;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(25,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    /* F100 method 7 key update consumes the new key frame. */
    make_req(&req, 0xF1000700u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    req.data = buf;
    req.data_len = 20;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.req = &req;
    record_event_calls = 0;
    TEST_ASSERT_EQUAL_INT(20,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_GREATER_THAN_INT(0, record_event_calls);

    /* F100 method 9 ESAM parameter write updates AuthOn. */
    make_req(&req, 0xF1000900u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[3] = 4;
    buf[9] = 0x00; buf[10] = 0x00; buf[11] = 0x07; buf[12] = 0x00;
    buf[13] = 2;
    req.data = buf;
    req.data_len = 21;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(21,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_HEX8(8, nd_mbase_AuthOn(&fake_mb));

    /* F100 method 0x0B IR request frames the response. */
    make_req(&req, 0xF1000B00u, ND_DL698_ACCESS_ACTION);
    req.channel = FR_698_CHL_IR;
    req.ca = 0x10;
    memset(buf, 0, sizeof(buf));
    req.data = buf;
    req.data_len = 10;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.length = 0;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(10,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_UINT16(42, rsp.length);

    /* F100 method 0x0C IR auth success tears down the session. */
    make_req(&req, 0xF1000C00u, ND_DL698_ACCESS_ACTION);
    req.channel = FR_698_CHL_RS485_1;
    req.ca = 0x00;
    memset(buf, 0, sizeof(buf));
    req.data = buf;
    req.data_len = 10;
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);
    rsp.req = &req;
    disconnect_calls = 0;
    TEST_ASSERT_EQUAL_INT(10,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));
    TEST_ASSERT_EQUAL_INT(1, disconnect_calls);

    /* F101 security-mode methods 1, 127, 128 and 129. */
    make_req(&req, 0xF1010100u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_integer;
    buf[1] = 0;
    req.data = buf;
    req.data_len = 2;
    TEST_ASSERT_EQUAL_INT(2,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    make_req(&req, 0xF1017F00u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_structure;
    buf[1] = 2;
    buf[2] = TYPE_OI;
    buf[3] = 0x20; buf[4] = 0x21;
    buf[5] = TYPE_long_unsigned;
    buf[6] = 0x00; buf[7] = 0x03;
    req.data = buf;
    req.data_len = 8;
    TEST_ASSERT_EQUAL_INT(6,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    make_req(&req, 0xF1018000u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_OI;
    buf[1] = 0x20; buf[2] = 0x21;
    req.data = buf;
    req.data_len = 3;
    TEST_ASSERT_EQUAL_INT(3,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    make_req(&req, 0xF1018100u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[0] = TYPE_array;
    buf[1] = 1;
    buf[4] = TYPE_OI;
    buf[5] = 0x20; buf[6] = 0x21;
    buf[7] = TYPE_long_unsigned;
    buf[8] = 0x00; buf[9] = 0x03;
    req.data = buf;
    req.data_len = 10;
    TEST_ASSERT_EQUAL_INT(10,
        nd_obj_action_other(fake_ctx, &row, &req, &rsp));
}

static void test_f100_esam_short_len2_rejected(void)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_obj_row_t row;
    uint8_t buf[16];

    memset(&row, 0, sizeof(row));
    memset(&rsp, 0, sizeof(rsp));
    memset(buf, 0, sizeof(buf));
    rsp.data = fake_scratch;
    rsp.capacity = sizeof(fake_scratch);

    /* len2 < 2 in esam_write_request must be rejected, not underflow. */
    make_req(&req, 0xF1000400u, ND_DL698_ACCESS_ACTION);
    buf[3] = 0;
    buf[4] = 0;
    buf[9] = 1;
    req.data = buf;
    req.data_len = 12;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(-DAR_OTHERS_ERROR,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    make_req(&req, 0xF1000900u, ND_DL698_ACCESS_ACTION);
    req.data = buf;
    req.data_len = 12;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(-DAR_OTHERS_ERROR,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));

    /* F100 method 3 rejects an octet-string length below the 2-byte prefix. */
    make_req(&req, 0xF1000300u, ND_DL698_ACCESS_ACTION);
    memset(buf, 0, sizeof(buf));
    buf[5] = 1;
    buf[6] = 0x00;
    req.data = buf;
    req.data_len = 7;
    rsp.req = &req;
    TEST_ASSERT_EQUAL_INT(-DAR_OTHERS_ERROR,
                          nd_obj_action_other(fake_ctx, &row, &req, &rsp));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_f100_get_all_esam_sources);
    RUN_TEST(test_4400_connect_get);
    RUN_TEST(test_general_set4_all_rows);
    RUN_TEST(test_4300_set_and_action_methods);
    RUN_TEST(test_frozen_set_and_all_action_methods);
    RUN_TEST(test_f20x_f30x_and_event_methods);
    RUN_TEST(test_f100_action_methods);
    RUN_TEST(test_f100_esam_write_and_f001_f101);
    RUN_TEST(test_f100_esam_short_len2_rejected);
    return UNITY_END();
}
