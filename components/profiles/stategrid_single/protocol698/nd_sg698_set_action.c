/* State Grid DL/T 698 SET/ACTION handlers, moved from map_698_set and
 * map_698_action behind the profile object model. The wire layouts, storage
 * offsets and legacy error precedence are unchanged; only target header and
 * context access moved behind the profile contracts. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "components/core/fifo/fifo.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/parameter_port.h"
#include "components/services/time_format/time_format.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "domains/power_control/tariff/tariff.h"

#define ND_SG_EVENT_SET 0xAAu
#define ND_SG_PROGRAM_END 0x03FFFFu
#define SEC_MAX ((SecurityMode_EXData_LEN - 1u) / 4u)
static int f101_parse(const uint8_t *p, uint16_t *oi, uint16_t *right);
static __attribute__((noinline)) void f101_entry_write(uint8_t *entry, uint16_t oi,
                                                        uint16_t right);

static unsigned short display_oad_wire_id(const uint8_t *oad1, uint8_t len);

#define read_u16be(p) buf_to_uint16_msb((uint8_t *)(uintptr_t)(p))

static void set_param_bytes(void *port, uint16_t id, uint8_t *buf, uint16_t len)
{
    (void)sg_param_write(port, id, buf, len);
}

static void get_param_bytes(void *port, uint16_t id, void *buf, uint16_t len)
{
    (void)sg_param_read(port, id, buf, len);
}

#ifdef __arm__
static __attribute__((noinline)) void set_static_bytes_arm(uint16_t id, uint8_t *buf,
                             uint16_t len)
{
    (void)sg_ee_region_io(NULL, SG_EE_STATIC, id, buf, len, 1);
}
#define set_static_bytes(port, id, buf, len) ((void)(port), set_static_bytes_arm((id), (buf), (len)))
#else
static __attribute__((noinline)) void set_static_bytes(void *port, uint16_t id, uint8_t *buf,
                             uint16_t len)
{
    (void)sg_ee_region_io(port, SG_EE_STATIC, id, buf, len, 1);
}
#endif

static __attribute__((noinline)) void record_event_simple(void *instance,
                                                          uint16_t event_id)
{
    record_event_no_mesg_pro(instance, NULL, event_id, NULL, 1);
}

static __attribute__((noinline)) int time_tag_invalid(
    struct mbase_control_block_t *m, const nd_dl698_object_req_t *req)
{
    return !nd_mbase_factor_mode(m)
           && (req->time_tag_valid != 1 || req->time_tag[0] == 0);
}

static void backup_param(void *instance, void *port, uint32_t src_oad,
                         uint16_t dst_id, uint16_t len)
{
    uint8_t temp[114] = { 0 };

    nd_sg698_read_oad(instance, src_oad, temp, len);
    set_param_bytes(port, dst_id, temp, len);
}

static __attribute__((noinline)) void store_oad_record(void *port,
                                                       uint16_t dst_id,
                                                       uint32_t oad)
{
    uint8_t temp[5];

    temp[0] = TYPE_OAD;
    uint32_to_buf_msb(oad, &temp[1]);
    set_param_bytes(port, dst_id, temp, 5);
}

static __attribute__((noinline)) void remove_slot(uint8_t *base, uint16_t total, uint8_t *slot)
{
    size_t tail = (size_t)(base + total - slot);

    if (tail > 4u) {
        memmove(slot, slot + 4u, tail - 4u);
    }
    memset(base + total - 4u, 0, 4);
}

/* Legacy nd_size() accepted any OAD the GET map could answer. Probe the
 * generated GET dispatcher with the scheme bits masked, as the legacy map
 * lookup did. */
int nd_sg698_oad_supported(void *ctx, uint32_t oad)
{
    return nd_sg698_read_oad(ctx, oad & 0xFFFF1FFFu,
                             nd_sg_profile_scratch(ctx), 2048) >= 0;
}

/* Let the OAD lookup drive both the record descriptor and its EEPROM
 * addresses; callers turn NULL into their legacy DAR. */
static const nd_obj_record_t *event_record_lookup(uint32_t oad,
                                                  nd_obj_record_addr_t *addr)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);

    if (record == NULL || nd_obj_record_resolve(oad, addr) < 0) {
        return NULL;
    }
    return record;
}

/* ---------------------------------------------------------------- record */

int set_event_report_flag_mode(void *instance, uint32_t oad, uint8_t value,
                               uint8_t mode)
{
    nd_obj_record_addr_t addr;
    uint32_t id;

    if (!nd_mb_valid(instance) || event_record_lookup(oad, &addr) == NULL) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (value > (mode ? 1 : 3)) {
        return -DAR_OTHERS_ERROR;
    }
    id = mode ? addr.report_mode : addr.report_flag;
    if (sg_param_write(stategrid_resource_port((stategrid_context_t *)instance),
                       (uint16_t)id, &value, 1) <= 0) {
        return -DAR_OTHERS_ERROR;
    }
    return 1;
}

int fr_set_event_report_flag_mode(void *instance, uint32_t oad,
                                  uint8_t *buf, uint8_t mode)
{
    uint8_t *p = buf;
    uint8_t value;
    int ret;

    if ((uint8_t)oad != 0 || p[0] != TYPE_enum) {
        return -DAR_OTHERS_ERROR;
    }
    value = p[1];
    ret = set_event_report_flag_mode(instance, oad, value, mode);
    if (ret <= 0) {
        return ret;
    }
    if (mode == 0) {
        report_3320flag_set_from_698(instance, oad, value);
    }
    stategrid_event_out_check(instance);
    return 2;
}

int event_clear_omd_add(void *instance, uint32_t omd, uint16_t chn)
{
    uint8_t tempbuf[7];

    (void)chn;
    tempbuf[0] = 0x01;
    tempbuf[1] = 0x01;
    tempbuf[2] = 0x53;
    uint32_to_buf_msb(omd, tempbuf + 3);
    return sg_param_write(
        stategrid_resource_port((stategrid_context_t *)instance),
        EventClr_List, tempbuf, 7);
}

int period_check1(uint16_t oi, uint16_t *capture_period)
{
    static const uint8_t k_max[7] = { 0u, 60u, 60u, 24u, 28u, 0u, 12u };
    uint8_t lo = (uint8_t)oi;
    if ((oi >> 8) != 0x50u || (lo != 0x11u && (lo > 11u || lo == 7u))) {
        return false;
    }
    uint16_t value = *capture_period;
    uint8_t max = lo < sizeof(k_max) ? k_max[lo] : 0u;
    if (max == 0u) {
        return value <= 1u;
    }
    if (value > max) {
        return lo == 6u ? DAR_OTHERS_ERROR : 0;
    }
    if (value == 0u) {
        *capture_period = 1u;
    }
    return true;
}

int period_check2(uint8_t scheme, uint16_t period, uint8_t *period_buf)
{
    uint8_t *tmp = period_buf;

    for (uint8_t i = 0; i < 8; i++) {
        uint16_t value = read_u16be(tmp + 1);
        if (tmp[0] != 0 && (i == scheme ? period != value : period == value)) {
            return false;
        }
        tmp += 3;
    }
    return true;
}

uint8_t capture_check(uint32_t oad, uint8_t *oad_buf)
{
    uint8_t count = oad_buf[0];
    uint8_t *tmp = oad_buf + 1;

    for (uint8_t i = 0; i < count; i++) {
        if (buf_to_uint32_msb(tmp) == oad) {
            return false;
        }
        tmp += 4;
    }
    return true;
}

static int oad_class_ok(uint32_t oad)
{
    uint16_t val = (uint16_t)(0xF000u & (oad >> 16));

    return (val >= 0x8000u && val != 0xF000u) ? -DAR_OTHERS_ERROR : 0;
}

/* Adding a capture OAD validates the scheme and GET support, with the two
 * legacy call sites preserving opposite error precedence. */
static __attribute__((noinline)) int capture_oad_ok(void *ctx, uint32_t oad, bool schem_first)
{
    uint8_t schem = get_OAD_Schem(oad);

    if (schem_first && (schem < 1 || schem > 4)) {
        return -DAR_OTHERS_ERROR;
    }
    if (nd_obj_oi_meter_type_valid(ctx, get_OAD_OI(oad)) < 0
        || !nd_sg698_oad_supported(ctx, oad)) {
        return -DAR_RW_REJECT;
    }
    if (!schem_first && (schem < 1 || schem > 4)) {
        return -DAR_OTHERS_ERROR;
    }
    return 0;
}

/* ----------------------------------------------------------- event class */

static __attribute__((noinline)) int event_capture_store(void *ctx, uint32_t oad,
                               const nd_obj_record_addr_t *addr,
                               uint8_t *tempbuf, uint16_t save_len,
                               int check_size)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);

    if (check_size && event_record_size_sectors(ctx, tempbuf, oad) <= 0) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (sg_param_write(port, (uint16_t)addr->capture, tempbuf, save_len) < 0) {
        return -DAR_OTHERS_ERROR;
    }
    if (modify_capture_clr_pro(ctx, oad) < 0) {
        return -DAR_OTHERS_ERROR;
    }
    (void)stategrid_report_3320_list_confirmed_all_channel(ctx, oad);
    return 0;
}

static int event_set_obj(void *ctx, struct mbase_control_block_t *m,
                         uint32_t oad, uint8_t *buf)
{
    uint8_t tempbuf[200];
    uint8_t *p = buf;
    nd_obj_record_addr_t addr;
    const nd_obj_record_t *record;
    uint8_t num, maxnum;

    if (get_OAD_Index(oad) != 0
        || (get_OAD_OI(oad) == 0x3013 && !nd_mbase_key_state(m))) {
        return -DAR_RW_REJECT;
    }
    record = event_record_lookup(oad, &addr);
    if (record == NULL) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    maxnum = (uint8_t)((record->capture_len - 1) >> 2);
    p++;
    num = *p++;
    if (num > maxnum) {
        return -DAR_OTHERS_ERROR;
    }
    tempbuf[0] = num;
    for (uint8_t i = 0; i < num; i++, p += 5) {
        int ret = capture_oad_ok(ctx, buf_to_uint32_msb(p + 1), true);
        if (ret < 0) {
            return ret;
        }
        memcpy(tempbuf + 1 + i * 4, p + 1, 4);
    }
    int ret = event_capture_store(ctx, oad, &addr, tempbuf,
                                  (uint16_t)(1 + num * 4), 1);
    return ret < 0 ? ret : (int)(p - buf);
}

static int event_set_para(void *ctx, struct mbase_control_block_t *m,
                          uint32_t oad, uint8_t *buf)
{
    struct event_para_pack_t para_pack;
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t *p = buf;
    uint8_t i, count, index = (uint8_t)oad;
    uint16_t s_len;

    memset(&para_pack, 0, sizeof(para_pack));
    if (nd_obj_event_para_pack(ctx, oad, &para_pack) < 0
        || (oad & 0xFFFF0000u) == 0x30110000u) {
        return -DAR_OTHERS_ERROR;
    }
    count = para_pack.para_num;
    if (index > count) {
        return -DAR_OTHERS_ERROR;
    }
    uint8_t start = index ? (uint8_t)(index - 1) : 0;
    uint8_t n = index ? 1 : count;
    if (index == 0) {
        if (p[0] != TYPE_structure || p[1] != count) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
    }
    for (i = start; i < start + n; i++) {
        if (*p != para_pack.event_para[i].tag) {
            return -DAR_OTHERS_ERROR;
        }
        p++;
        mem_swap_cpy(para_pack.event_para[i].ctrlblock_para, p,
                     para_pack.event_para[i].datalen);
        p += para_pack.event_para[i].datalen;
    }
    uint32_t start_off = nd_mbase_offset_OverCurrent_threshold();

    s_len = (uint16_t)(nd_mbase_offset_ZeroLineErrS_duration_para()
                       - start_off
                       + sizeof(nd_mbase_ZeroLineErrS_duration_para(m)));
    set_static_bytes(port, start_off,
                     (uint8_t *)&nd_mbase_OverCurrent_threshold(m), s_len);
    return (int)(p - buf);
}

int nd_obj_set_event(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    uint16_t oi;
    uint8_t attr;
    uint8_t *buf = (uint8_t *)req->data;
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);

    (void)row;
    (void)rsp;
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    oi = get_OAD_OI(req->oad);
    attr = get_OAD_Attribute(req->oad);
    int base = (uint16_t)(oi - 0x3000u) <= 8u || oi == 0x300Bu;
    uint8_t a0 = base ? 2 : 3;
    if (attr == a0) {
        return event_set_obj(ctx, m, req->oad, buf);
    }
    if (attr == (uint8_t)(a0 + 3)) {
        return event_set_para(ctx, m, req->oad, buf);
    }
    if (attr == (base ? 11 : 8)) {
        return fr_set_event_report_flag_mode(ctx, req->oad, buf, 0);
    }
    if (attr == (base ? 15 : 11)) {
        return fr_set_event_report_flag_mode(ctx, req->oad, buf, 1);
    }
    return -DAR_RW_REJECT;
}

static int event_edit_capture(void *ctx, struct mbase_control_block_t *m,
                              uint32_t id, uint8_t *buf, int add)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t tempbuf[200];
    uint8_t i, num, maxnum, found = 0;
    uint32_t capture_oad;
    nd_obj_record_addr_t addr;
    const nd_obj_record_t *record;

    record = event_record_lookup(id, &addr);
    if (record == NULL) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    maxnum = (uint8_t)((record->capture_len - 1) >> 2);
    if (*buf != TYPE_OAD || (id & 0xF0000000u) != 0x30000000u) {
        return -DAR_TYPE_NOT_MATCH;
    }
    capture_oad = buf_to_uint32_msb(buf + 1);
    if (get_OAD_OI(id) == 0x3013 && !nd_mbase_key_state(m)) {
        return -DAR_RW_REJECT;
    }
    int ret = add ? capture_oad_ok(ctx, capture_oad, false)
                  : oad_class_ok(capture_oad);
    if (ret < 0) {
        return ret;
    }
    if (sg_param_read(port, (uint16_t)addr.capture, tempbuf, sizeof(tempbuf)) < 0) {
        if (!add) {
            return -DAR_OTHERS_ERROR;
        }
        tempbuf[0] = 0;
    }
    num = tempbuf[0];
    if (add ? (num >= maxnum) : (num > maxnum || num == 0)) {
        return add ? -DAR_BUFFER_OVERFLOW : -DAR_OTHERS_ERROR;
    }
    for (i = 0; i < num; i++) {
        if (capture_oad == buf_to_uint32_msb(tempbuf + 1 + i * 4)) {
            found = 1;
            break;
        }
    }
    if (add) {
        if (found) {
            return -DAR_RW_REJECT;
        }
        memcpy(tempbuf + 1 + num * 4, buf + 1, 4);
        tempbuf[0] = (uint8_t)(num + 1);
    } else {
        if (!found) {
            return -DAR_OTHERS_ERROR;
        }
        remove_slot(tempbuf, record->capture_len, tempbuf + 1 + i * 4);
        tempbuf[0] = (uint8_t)(num - 1);
    }
    ret = event_capture_store(ctx, id, &addr, tempbuf, record->capture_len, add);
    return ret < 0 ? ret : 5;
}

int nd_obj_action_event(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p = (uint8_t *)req->data;
    uint8_t method;
    uint16_t oi;
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);

    (void)row;
    (void)rsp;
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    oi = get_OAD_OI(req->oad);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    switch (method) {
    case 1:
        if (p[0] != TYPE_integer || p[1] != 0) {
            return -DAR_OTHERS_ERROR;
        }
        if (time_tag_invalid(m, req)) {
            return -DAR_TIME_TAG_INVALID;
        }
        if ((uint16_t)(oi - 0x3013u) <= 2u) {
            return -DAR_RW_REJECT;
        }
        (void)event_clear_omd_add(ctx, req->oad, 0);
        if (clr_record(ctx, req->oad) < 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        (void)stategrid_report_3320_list_confirmed_all_channel(ctx, req->oad);
        nd_mbase_flag_event_clear(m) = 0;
        record_event_simple(ctx, EventClrS);
        return 2;
    case 4:
    case 5:
        return event_edit_capture(ctx, m, req->oad, p, method == 4);
    default:
        return -DAR_RW_REJECT;
    }
}

/* --------------------------------------------------------- parameter SET */

typedef struct {
    uint16_t s_index;
    uint16_t oad;
    uint8_t kind_off; /* bits 0..1: offset, bits 2..7: kind (set4300) or flags (general) */
    uint8_t len;
} general_set4_t;
_Static_assert(sizeof(general_set4_t) == 6u, "compact general_set4_t");

#define SET4_ROW(idx, oad, k, off, len) \
    { (idx), (oad), (uint8_t)(((k) << 2) | (off)), (len) }

/* 0x4300 row validation kind. */
#define SET4K_DESC 1u
#define SET4K_DATE 2u
#define SET4K_BOOL 3u

/* 0x4008.. general row kind (single value per row). */
#define SET4_REJECT 1u
#define SET4_FACTORY 2u
#define SET4_FACTORY_ASCII 3u
#define SET4_ASSET 4u
#define SET4_CHANGE_TIME 5u
#define SET4_WEEKEND 6u
#define SET4_WEEKDAY 7u
#define SET4_PASSWORD 8u

static const general_set4_t set4300_table[] = {
    SET4_ROW(Device_descriptor, 0x0200, SET4K_DESC, 0x02, 32),
    SET4_ROW(Factory_No,        0x0301, 0,          0x02, 4),
    SET4_ROW(Version_SoftWare,  0x0302, 0,          0x02, 4),
    SET4_ROW(Date_SoftWare,     0x0303, 0,          0x02, 6),
    SET4_ROW(Version_HardWare,  0x0304, 0,          0x02, 4),
    SET4_ROW(Date_HardWare,     0x0305, 0,          0x02, 6),
    SET4_ROW(Extend_Info,       0x0306, 0,          0x02, 8),
    SET4_ROW(Produced_Date,     0x0400, SET4K_DATE, 0x01, 7),
    SET4_ROW(FollowReport_en,   0x0700, SET4K_BOOL, 0x01, 1),
    SET4_ROW(ActiveReport_en,   0x0800, SET4K_BOOL, 0x01, 1),
    SET4_ROW(Comm_Master_en,    0x0900, 0,          0x01, 1),
};

static const general_set4_t general_set4_table[] = {
    SET4_ROW(SeasonTable_Changetime, 0x4008, SET4_CHANGE_TIME,   0x01, 7),
    SET4_ROW(DayTable_Changetime,    0x4009, SET4_CHANGE_TIME,   0x01, 7),
    SET4_ROW(Weekend,                0x4012, SET4_WEEKEND,       0x02, 1),
    SET4_ROW(WeekendFee,             0x4013, SET4_WEEKDAY,       0x01, 1),
    SET4_ROW(Meter_CT,               0x401C, SET4_REJECT,        0x01, 4),
    SET4_ROW(Meter_PT,               0x401D, SET4_REJECT,        0x01, 4),
    SET4_ROW(Pulse_Width,            0x4102, SET4_FACTORY,       0x01, 1),
    SET4_ROW(ASCII_AssetsMan,        0x4103, SET4_ASSET,         0x02, 32),
    SET4_ROW(ASCII_Un,               0x4104, SET4_FACTORY,       0x02, 6),
    SET4_ROW(ASCII_Ib,               0x4105, SET4_FACTORY,       0x02, 6),
    SET4_ROW(ASCII_Imax,             0x4106, SET4_FACTORY,       0x02, 6),
    SET4_ROW(ASCII_AccuracyClass1,   0x4107, SET4_FACTORY,       0x02, 4),
    SET4_ROW(Meter_Const1,           0x4109, SET4_FACTORY,       0x01, 4),
    SET4_ROW(ASCII_MeterType,        0x410B, SET4_FACTORY_ASCII, 0x02, 32),
    SET4_ROW(SoftWareNo,             0x4111, SET4_FACTORY_ASCII, 0x02, 16),
    SET4_ROW(Meter_Password,         0x4401, SET4_PASSWORD,      0x02, 8),
};

static const general_set4_t *find_set4(const general_set4_t *table,
                                       size_t count, uint16_t key)
{
    for (size_t i = 0; i < count; i++) {
        if (table[i].oad == key) {
            return &table[i];
        }
    }
    return NULL;
}

static int store_set4_row(void *instance, uint8_t *p, uint16_t buf_size,
                          const general_set4_t *entry, int event_out)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *ptr_tmp = nd_sg_profile_scratch(instance);
    uint16_t tag_datalen = axdr_get_len(p, buf_size);
    uint8_t offset = (uint8_t)(entry->kind_off & 3u);
    uint16_t datalen;

    memset(ptr_tmp, 0, offset + entry->len);
    if (offset > tag_datalen) {
        return -DAR_OTHERS_ERROR;
    }
    datalen = (uint16_t)(tag_datalen - offset);
    if (datalen > entry->len) {
        return -DAR_BUFFER_OVERFLOW;
    }
    ndv_memcopy(ptr_tmp, p + offset, datalen);
    set_param_bytes(port, entry->s_index, ptr_tmp, entry->len);
    if (event_out) {
        stategrid_event_out_check(instance);
    }
    return tag_datalen;
}

static __attribute__((noinline)) int general_set_4_para(
    void *instance, struct mbase_control_block_t *m,
    uint32_t id, uint8_t *buf, uint16_t buf_size)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    const general_set4_t *entry = find_set4(
        general_set4_table,
        sizeof(general_set4_table) / sizeof(general_set4_table[0]),
        (uint16_t)(id >> 16));
    uint8_t *p = buf;
    uint8_t timer[6];
    uint8_t flags;

    if (entry == NULL) {
        return 0;
    }
    flags = (uint8_t)(entry->kind_off >> 2);
    if ((uint8_t)((id & 0x00001F00u) >> 8) != 0x02
        || flags == SET4_REJECT) {
        return -DAR_RW_REJECT;
    }
    if ((flags == SET4_FACTORY || flags == SET4_FACTORY_ASCII)
        && !nd_mbase_factor_mode(m)) {
        return -DAR_RW_REJECT;
    }
    if (flags == SET4_ASSET) {
        if (*p != 0x0A) {
            return -DAR_TYPE_NOT_MATCH;
        }
    } else if (flags == SET4_FACTORY_ASCII && *p != 0x0A) {
        return -DAR_RW_REJECT;
    }
    if (flags == SET4_WEEKEND) {
        if (*p != 4) {
            return -DAR_TYPE_NOT_MATCH;
        }
        nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    } else if (flags == SET4_WEEKDAY) {
        if (*p != 17) {
            return -DAR_TYPE_NOT_MATCH;
        }
        if ((uint8_t)(p[1] - 1u) >= ND_TARIFF_MAX_DAY_TABLES) {
            return -DAR_OTHERS_ERROR;
        }
        nd_sg698_read_oad(instance, id, timer, 2);
        set_param_bytes(port, BeforSet_WeekTab, timer, 2);
        record_event_simple(instance, WeekTabWrS);
        nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    } else if (flags == SET4_CHANGE_TIME) {
        if (!(p[7] == 0xFF
              && (p[1] | p[2] | p[3] | p[4] | p[5] | p[6]) == 0)) {
            uint16_t year2 = read_u16be(p + 1);

            if (year2 != 0 && year2 < 2000) {
                return -DAR_RW_REJECT;
            }
            year2 = (uint16_t)(year2 - 2000);
            timer[0] = p[4];
            timer[1] = p[3];
            timer[2] = (uint8_t)year2;
            timer[3] = p[5];
            timer[4] = p[6];
            timer[5] = 0;
            if (Time_Format_Check(&timer[3]) || Date_Format_Check(timer)) {
                return -DAR_OTHERS_ERROR;
            }
        }
        p[7] = 0xFF;
        nd_mbase_Fee(m) |= F_ChangeTmOn;
    } else if (flags == SET4_PASSWORD) {
        nd_mbase_password_err_cnt(m) = 0;
    }
    return store_set4_row(instance, p, buf_size, entry, 0);
}

static int set_support_protocol_list(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t *tmp = nd_sg_profile_scratch(instance);
    uint8_t index = (uint8_t)id;

    if (index > 3u) {
        return -DAR_OTHERS_ERROR;
    }
    uint8_t start = 0u, count = 1u;
    if (index == 0u) {
        count = p[1];
        if (p[0] != TYPE_array || count > 3u) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        tmp[0] = count;
    } else {
        start = (uint8_t)(index - 1u);
        get_param_bytes(port, Protocol_List, tmp, 76u);
    }
    for (uint8_t i = 0u; i < count; i++) {
        uint8_t len = p[1];
        if (p[0] != TYPE_visible_string || len > 24u) {
            return -DAR_OTHERS_ERROR;
        }
        ndv_memcopy(tmp + 1u + (uint16_t)(start + i) * 25u, &p[1],
                    (uint16_t)(len + 1u));
        p += len + 2u;
    }
    set_param_bytes(port, Protocol_List, tmp,
                    index == 0u ? (uint16_t)(1u + count * 25u) : 76u);
    return (int)(p - buf);
}

static __attribute__((noinline)) int parse_datetime(const uint8_t *p, uint8_t *timer,
                          uint16_t max_year)
{
    uint16_t year2 = read_u16be((uint8_t *)p);

    if (year2 < 2000 || (max_year != 0 && year2 >= max_year)) {
        return 0;
    }
    year2 = (uint16_t)(year2 - 2000);
    timer[0] = p[3];
    timer[1] = p[2];
    timer[2] = (uint8_t)year2;
    timer[3] = p[4];
    timer[4] = p[5];
    timer[5] = p[6];
    return !(Date_Format_Check(timer) || Time_Format_Check(&timer[3]));
}

static __attribute__((noinline)) int set4300(
    void *instance, struct mbase_control_block_t *m,
    uint32_t id, uint8_t *buf, uint16_t buf_size)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    const general_set4_t *entry = find_set4(
        set4300_table, sizeof(set4300_table) / sizeof(set4300_table[0]),
        (uint16_t)id);
    uint8_t *p = buf;
    uint8_t j, i, timer[6], num, tmpbuf[13] = { 0 };
    uint16_t idl = (uint16_t)id;

    if (entry != NULL) {
        uint8_t kind = (uint8_t)(entry->kind_off >> 2);

        if (kind == SET4K_DESC) {
            if (!nd_mbase_factor_mode(m)) {
                return -DAR_RW_REJECT;
            }
            if (p[1] > 32) {
                return -DAR_TYPE_NOT_MATCH;
            }
        } else if (kind == SET4K_DATE) {
            if (!nd_mbase_factor_mode(m)) {
                return -DAR_RW_REJECT;
            }
            if (!parse_datetime(p + 1, timer, 0)) {
                return -DAR_RW_REJECT;
            }
        } else if (kind == SET4K_BOOL && *p != 3) {
            return -DAR_TYPE_NOT_MATCH;
        }
        return store_set4_row(instance, p, buf_size, entry, 1);
    }

    switch (idl) {
    case 0x0300:
        if (!nd_mbase_factor_mode(m)) {
            return -DAR_RW_REJECT;
        }
        num = p[1];
        if (p[0] != TYPE_structure || num != 6) {
            return -DAR_TYPE_NOT_MATCH;
        }
        p += 2;
        for (j = 1; j <= 6; j++) {
            const general_set4_t *row = &set4300_table[j];

            if (p[0] != TYPE_visible_string || p[1] != row->len) {
                return -DAR_TYPE_NOT_MATCH;
            }
            set_param_bytes(port, row->s_index, p + 2, row->len);
            p += 2 + row->len;
        }
        return (int)(p - buf);
    case 0x0600:
    case 0x0601:
    case 0x0602:
    case 0x0603:
        if (!nd_mbase_factor_mode(m)) {
            return -DAR_RW_REJECT;
        }
        return set_support_protocol_list(instance, id, buf);
    case 0x0A00:
        num = p[1];
        if (p[0] != TYPE_array || num > 3) {
            return -DAR_TYPE_NOT_MATCH;
        }
        p += 2;
        tmpbuf[0] = num;
        for (i = 0; i < num; i++) {
            uint32_t chn;

            if (*p++ != TYPE_OAD) {
                return -DAR_OTHERS_ERROR;
            }
            chn = buf_to_uint32_msb(p);
            p += 4;
            if (chn != 0xf2010201u && chn != 0xf2090201u) {
                return -DAR_OTHERS_ERROR;
            }
            uint32_to_buf_lsb(chn, &tmpbuf[4 * i + 1]);
        }
        set_param_bytes(port, Report_channel, tmpbuf, 13);
        stategrid_event_out_check(instance);
        return (int)(p - buf);
    default:
        return -DAR_RW_REJECT;
    }
}

static int check_data_400c(uint8_t *p, uint8_t index)
{
    static const uint8_t max_v[5] = {
        ND_TARIFF_MAX_SEASONS, ND_TARIFF_MAX_DAY_TABLES,
        ND_TARIFF_MAX_PERIODS, ND_TARIFF_MAX_FEES, ND_TARIFF_MAX_HOLIDAYS,
    };
    static const uint8_t err_dar[5] = {
        DAR_TIME_ZONE_EXCEED, DAR_OTHERS_ERROR, DAR_DAY_INTERVAL_EXCEED,
        DAR_TARIFF_NUM_EXCEED, DAR_BUFFER_OVERFLOW,
    };

    if (index >= 5 || p[1] <= max_v[index]) {
        return 0;
    }
    return err_dar[index];
}

int after_Time_set_hook(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    record_rollback_after_set_time(instance, 0);
    nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    nd_mbase_RTCErrS_status(m) = 0;
    clr_last_bill_time(instance, LastBillingTime);
    clr_last_bill_time(instance, LastDayFreezTime);
    {
        struct tm *time = nd_sg_profile_time_mut((stategrid_context_t *)instance);
        if (time->tm_sec == 0) {
            time->tm_sec = 1;
        }
    }
    write_powerdown_time(instance);
    return 1;
}

unsigned long GetTotalSec(unsigned char *Addr)
{
    unsigned long Min = GetTotalMin(Addr + 1);
    unsigned long Sec = *Addr;
    return Sec + Min * 60;
}

int nd_sg_apply_rtc(void *instance, const uint8_t *settime,
                    uint16_t event_id, int check_day)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t raw[7], saved[7];

    rtc_get_from_tm(instance, raw);
    mem_swap_cpy(saved, raw, 7);
    set_param_bytes(port, BeforSetT_Time, saved, 7);
    (void)write_mcu_rtc(0, (uint8_t *)settime, 7);
    (void)read_mcu_rtc(0x00, nd_sg_profile_time_mut(
                                (stategrid_context_t *)instance));
    if (check_day) {
        const struct tm *now =
            nd_sg_profile_time((stategrid_context_t *)instance);
        uint16_t old_year = read_u16be(saved);
        if (saved[3] != (uint8_t)now->tm_mday
            || saved[2] != (uint8_t)(now->tm_mon + 1)
            || old_year != (uint16_t)(now->tm_year + 1900)) {
            nd_mbase_boardadjtime(nd_mb_mbase(instance)) = 0;
        }
    }
    rtc_get_from_tm(instance, raw);
    mem_swap_cpy(saved, raw, 7);
    set_param_bytes(port, AfterSetT_Time, saved, 7);
    record_event_simple(instance, event_id);
    (void)after_Time_set_hook(instance);
    return 8;
}

static int rtc_finish_set(void *instance, uint8_t *p,
                          const uint8_t *week_src, uint16_t event_id,
                          int check_day)
{
    uint8_t settime[7];
    uint16_t oad = read_u16be(p);

    settime[5] = BYTE_BCD((uint8_t)(oad - 2000));
    for (uint8_t i = 0; i < 5; i++) {
        settime[4 - i] = BYTE_BCD(p[2 + i]);
    }
    settime[6] = GetWeek((unsigned char *)week_src);
    return nd_sg_apply_rtc(instance, settime, event_id, check_day);
}

static int set_4000_time(void *instance, uint32_t id, uint8_t *buf)
{
    uint8_t *p = buf;
    uint8_t timer[6];

    (void)id;
    if (p[0] != TYPE_date_time_s) {
        return -DAR_TYPE_NOT_MATCH;
    }
    p++;
    if (!parse_datetime(p, timer, 2100)) {
        return -DAR_OTHERS_ERROR;
    }
    return rtc_finish_set(instance, p, timer, SetTimeS, 1);
}

static int set_4000_limit(void *instance, struct mbase_control_block_t *m,
                          uint32_t id, uint8_t *buf)
{
    static const uint16_t limits[2] = {
        (uint16_t)nd_mbase_offset_Limit_T_Min(),
        (uint16_t)nd_mbase_offset_Limit_T_Max(),
    };
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);

    if (index > 2) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0) {
        p += 2;
    }
    for (uint8_t i = 0; i < 2; i++) {
        if (index == (uint8_t)(2u - i)) {
            continue;
        }
        uint16_t off = limits[i];
        p++;
        uint16_t value = read_u16be(p);
        *(uint16_t *)((uint8_t *)m + off) = value;
        set_static_bytes(port, off,
                         (uint8_t *)m + off, 2);
        p += 2;
    }
    return (int)(p - buf);
}

static int set_4001_address(void *instance, struct mbase_control_block_t *m,
                            uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buffer[6] = { 0 };
    uint8_t len = buf[1];

    if (get_OAD_Attribute(id) != 0x02) {
        return -DAR_RW_REJECT;
    }
    if (len > 6) {
        return -DAR_BUFFER_OVERFLOW;
    }
    memcpy(&buffer[6 - len], buf + 2, len);
    if (BCD_Check(buffer, 6) == 1) {
        return -DAR_TYPE_NOT_MATCH;
    }
    mem_swap_cpy(nd_mbase_tsa(m), buffer, 6);
    set_static_bytes(port, nd_mbase_offset_tsa(), nd_mbase_tsa(m), 6);
    return (int)(2u + len);
}

static int set_4004_location(void *instance, uint32_t id, uint8_t *buf)
{
    typedef struct {
        uint16_t param;
        uint8_t off;
        uint8_t len;
    } loc_t;
    static const loc_t locs[3] = {
        { Meter_Location1, 2, 10 },
        { Meter_Location2, 12, 10 },
        { Meter_Location3, 22, 5 },
    };
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t index = (uint8_t)(id & 0xFFu);

    if (get_OAD_Attribute(id) != 0x02 || index > 3) {
        return -DAR_RW_REJECT;
    }
    if (index == 0 && (buf[5] > 1 || buf[15] > 1)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    uint8_t first = index ? (uint8_t)(index - 1u) : 0u;
    uint8_t end = index ? index : 3u;
    for (uint8_t i = first; i < end; i++) {
        set_param_bytes(port, locs[i].param,
                        index ? buf : buf + locs[i].off, locs[i].len);
    }
    return index ? locs[first].len : 27;
}

static int set_4007_lcd(void *instance, struct mbase_control_block_t *m,
                        uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    typedef struct {
        uint16_t off;
        uint8_t len;
        uint8_t min;
        uint8_t max;
    } lcd_field_t;
    static const lcd_field_t fields[7] = {
        { (uint16_t)nd_mbase_offset_lcd_poweron_all_dis_time(), 1, 5, 30 },
        { (uint16_t)nd_mbase_offset_backlight_key_time(), 2, 0, 255 },
        { (uint16_t)nd_mbase_offset_lcd_checkdis_keep_sec(), 2, 0, 255 },
        { (uint16_t)nd_mbase_offset_lcd_nopower_key_keep_sec(), 2, 0, 255 },
        { (uint16_t)nd_mbase_offset_energy_point(), 1, 0, 4 },
        { (uint16_t)nd_mbase_offset_power_point(), 1, 0, 4 },
        { (uint16_t)nd_mbase_offset_lcd_12_mean(), 1, 0, 1 },
    };

    if (get_OAD_Attribute(id) != 0x02 || index > 7) {
        return -DAR_OTHERS_ERROR;
    }
    if (index == 0) {
        p += 2;
    }
    uint8_t first = index ? (uint8_t)(index - 1u) : 0u;
    uint8_t n = index ? 1u : 7u;
    uint8_t *q = p;
    for (uint8_t i = 0; i < n; i++) {
        const lcd_field_t *f = &fields[first + i];
        if (f->len == 1u
            && (uint8_t)(q[1] - f->min) > (uint8_t)(f->max - f->min)) {
            return -DAR_OTHERS_ERROR;
        }
        q += 1u + f->len;
    }
    for (uint8_t i = 0; i < n; i++) {
        const lcd_field_t *f = &fields[first + i];
        p++;
        mem_swap_cpy((uint8_t *)m + f->off, p, f->len);
        p += f->len;
    }
    set_static_bytes(port, fields[first].off,
                     (uint8_t *)m + fields[first].off,
                     index ? fields[first].len
                           : (uint16_t)(nd_mbase_offset_lcd_autodis_list_num()
                                        - fields[0].off));
    return (int)(p - buf);
}

static int set_4011_holiday(void *instance, struct mbase_control_block_t *m,
                            uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t timer[6];
    uint16_t year2 = read_u16be(buf + 3);

    if ((uint8_t)(index - 1) >= ND_TARIFF_MAX_HOLIDAYS) {
        return -DAR_RW_REJECT;
    }
    if ((buf[3] & buf[4] & buf[5] & buf[6] & buf[7] & buf[9]) != 0xFF) {
        if ((uint8_t)(buf[9] - 1) >= ND_TARIFF_MAX_DAY_TABLES) {
            return -DAR_RW_REJECT;
        }
        if (year2 < 2000) {
            return -DAR_OTHERS_ERROR;
        }
        timer[0] = buf[6];
        timer[1] = buf[5];
        timer[2] = (uint8_t)(year2 - 2000);
        if (Date_Format_Check(timer)) {
            return -DAR_OTHERS_ERROR;
        }
        if (buf[7] != GetWeek(timer)) {
            return -DAR_RW_REJECT;
        }
    }
    backup_param(instance, port, id, BeforSet_Holiday, 10);
    store_oad_record(port, Set_Holiday_Oad, id);
    memcpy(timer, buf + 3, 5);
    timer[5] = buf[9];
    set_param_bytes(port, (uint16_t)(HoliDay_Table + (index - 1)), timer, 6);
    record_event_simple(instance, HolidayWrS);
    nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    return 10;
}

static int tariff_flow_ok(const uint8_t *buffer, uint8_t num, int day)
{
    uint16_t max_v = 0;
    uint16_t last_v = 0;
    uint16_t first_v = 0;
    uint8_t first_fee = 0;
    uint8_t last_fee = 0;
    uint16_t rotate = day ? 1440u : 0x1200u;
    uint16_t spacing = day ? 15u : 1u;
    uint16_t scale = day ? 60u : 256u;

    for (uint8_t i = 0; i < num; i++) {
        uint8_t hi = buffer[i * 3];
        uint8_t lo = buffer[i * 3 + 1];
        uint8_t fee = buffer[i * 3 + 2];
        uint16_t cur = (uint16_t)(hi * scale + lo + max_v);

        if (i == 0) {
            first_v = cur;
            first_fee = fee;
        } else {
            if (cur < last_v) {
                if (max_v == 0) {
                    max_v = rotate;
                    cur = (uint16_t)(cur + max_v);
                } else {
                    return -DAR_RW_REJECT;
                }
            }
            if (max_v && (uint16_t)(cur - max_v + spacing) > first_v
                && ((uint16_t)(cur - max_v) != first_v || fee != first_fee)) {
                return -DAR_RW_REJECT;
            }
            if (fee != last_fee && cur < (uint16_t)(last_v + spacing)) {
                return -DAR_RW_REJECT;
            }
        }
        last_v = cur;
        last_fee = fee;
    }
    return 0;
}

static int tariff_error_dar(nd_tariff_error_t error, int day)
{
    static const uint8_t dar[2][8] = {
        { 0, DAR_TIME_ZONE_EXCEED, DAR_TIME_ZONE_EXCEED,
          DAR_RW_REJECT, DAR_RW_REJECT, DAR_RW_REJECT,
          DAR_RW_REJECT, DAR_RW_REJECT },
        { 0, DAR_DAY_INTERVAL_EXCEED, DAR_DAY_INTERVAL_EXCEED,
          DAR_TARIFF_NUM_EXCEED, DAR_RW_REJECT, DAR_RW_REJECT,
          DAR_RW_REJECT, DAR_RW_REJECT },
    };

    return -(int)dar[day != 0][error];
}

static int tariff_check(void *port, const nd_tariff_interval_t *entries,
                        uint8_t *buffer, uint8_t num, int day)
{
    uint8_t count = 0;

    if (tariff_flow_ok(buffer, num, day) < 0) {
        return -DAR_RW_REJECT;
    }
    get_param_bytes(port, (uint16_t)(SeasonDay_Para + (day ? 3 : 1)),
                    &count, 1);
    return tariff_error_dar(day ? nd_tariff_validate_periods(entries, num,
                                                             count)
                                : nd_tariff_validate_seasons(entries, num,
                                                             count),
                            day);
}

static const uint16_t tariff_table_base[4] = {
    Season_Table0,
    (uint16_t)(Season_Table0 + 14),
    Day_Table00,
    (uint16_t)(Day_Table00 + 8),
};

static __attribute__((noinline)) int set_tariff_table(
    void *instance, struct mbase_control_block_t *m,
    uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint16_t oad = (uint16_t)(id >> 16);
    uint8_t index = (uint8_t)id;
    uint8_t buffer[42], temp[3] = { 0 }, i, num;
    nd_tariff_interval_t entries[ND_TARIFF_MAX_PERIODS];
    int is_day = (oad & 2u) != 0;
    int backup = (oad & 1u) != 0;
    uint16_t addr = tariff_table_base[oad & 3u];

    if (is_day ? (index == 0 || index > ND_TARIFF_MAX_DAY_TABLES)
               : (index > ND_TARIFF_MAX_SEASONS)) {
        return is_day ? -DAR_RW_REJECT : -DAR_TIME_ZONE_EXCEED;
    }
    if (!backup && !nd_mbase_factor_mode(m)) {
        return -DAR_RW_REJECT;
    }
    if (!is_day && index != 0) {
        if (p[0] != TYPE_structure || p[1] != 3
            || (uint8_t)(p[3] - 1) >= 12
            || (uint8_t)(p[5] - 1) >= nd_calendar_days_in_month(p[3], 2001)
            || (uint8_t)(p[7] - 1) >= ND_TARIFF_MAX_DAY_TABLES) {
            return -DAR_RW_REJECT;
        }
        if (backup) {
            backup_param(instance, port, 0x40150200u, BeforSet_SeasonT, 114);
        }
        buffer[0] = p[3];
        buffer[1] = p[5];
        buffer[2] = p[7];
        p += 8;
        get_param_bytes(port, SeasonDay_Para, &num, 1);
        if (num > ND_TARIFF_MAX_SEASONS) num = ND_TARIFF_MAX_SEASONS;
        for (i = 0; i < num; i++) {
            get_param_bytes(port, (uint16_t)(addr + i), temp, 3);
            if (buffer[0] == temp[0] && buffer[1] == temp[1]
                && buffer[2] != temp[2]) {
                return -DAR_RW_REJECT;
            }
        }
    } else {
        num = p[1];
        if (num == 0) {
            return is_day ? -DAR_OTHERS_ERROR : -DAR_RW_REJECT;
        }
        if (num > (is_day ? ND_TARIFF_MAX_PERIODS : ND_TARIFF_MAX_SEASONS)) {
            return is_day ? -DAR_DAY_INTERVAL_EXCEED : -DAR_TIME_ZONE_EXCEED;
        }
        p += 2;
        for (i = 0; i < num; i++, p += 8) {
            if (is_day && (((p[0] ^ TYPE_structure) | (p[1] ^ 3u)
                            | (p[2] ^ TYPE_unsigned) | (p[4] ^ TYPE_unsigned)
                            | (p[6] ^ TYPE_unsigned)) != 0u
                           || p[3] > 23 || p[5] > 59
                           || (uint8_t)(p[7] - 1) >= ND_TARIFF_MAX_FEES)) {
                return (p[7] > ND_TARIFF_MAX_FEES)
                           ? -DAR_TARIFF_NUM_EXCEED : -DAR_RW_REJECT;
            }
            buffer[i * 3] = p[3];
            buffer[i * 3 + 1] = p[5];
            buffer[i * 3 + 2] = p[7];
            entries[i].start = (uint16_t)(((uint16_t)p[3] << 8) | p[5]);
            entries[i].value = p[7];
        }
        {
            int dar = tariff_check(port, entries, buffer, num, is_day);
            if (dar < 0) return dar;
        }
        if (backup) {
            if (is_day) {
                backup_param(instance, port, id, BeforSet_DayTab, 114);
                store_oad_record(port, Set_DayTab_Oad, id);
            } else {
                backup_param(instance, port, 0x40150200u, BeforSet_SeasonT, 114);
            }
        }
        for (i = num; i < ND_TARIFF_MAX_PERIODS; i++) {
            memcpy(&buffer[i * 3], &buffer[(i - 1) * 3], 3);
        }
    }
    set_param_bytes(port, (uint16_t)(addr + (index ? index - 1 : 0)),
                    buffer, (uint16_t)((is_day || index == 0) ? 42 : 3));
    record_event_simple(instance, is_day ? DayTabWrS : SeasonTabWrS);
    nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    return (int)(p - buf);
}

static __attribute__((noinline)) int set_4116_balance(
    void *instance, struct mbase_control_block_t *m,
    uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t temp[20] = { 0 };
    uint8_t num = 1;

    if (index > 3) {
        return -DAR_RW_REJECT;
    }
    nd_sg698_read_oad(instance, 0x41160200, temp, 20);
    set_param_bytes(port, BeforSet_Balance, temp, 20);
    if (index == 0) {
        if (p[1] > 0x03) {
            return -DAR_RW_REJECT;
        }
        num = p[1];
        p += 2;
    }
    for (uint8_t i = 0; i < num; i++) {
        uint8_t pair[2];
        uint8_t day = p[3];
        uint8_t mon = p[5];
        uint16_t s_index;

        p += 6;
        if (!((day == 99 && mon == 99)
              || ((uint8_t)(day - 1) < 28 && mon <= 23))) {
            return -DAR_OTHERS_ERROR;
        }
        pair[0] = day;
        pair[1] = mon;
        s_index = (uint16_t)(Balance_Time
                             + (index == 0 ? i : index - 1));
        set_param_bytes(port, s_index, pair, 2);
        if (index == 0) {
            pair[0] = 0xAA;
            pair[1] = 0xAA;
            get_param_bytes(port, s_index, pair, 2);
        }
        if (index <= 1 && i == 0
            && (pair[0] != temp[5] || pair[1] != temp[7])) {
            nd_mbase_first_MbillDay_flag(m) = 0x5A;
            record_event_simple(instance, BillFreeze);
        }
    }
    record_event_simple(instance, BillDayWrS);
    return (int)(p - buf);
}

int nd_obj_set_parameter(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p;
    uint16_t oad;
    uint8_t attribute, index;
    int len;
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);

    (void)row;
    (void)rsp;
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    p = (uint8_t *)req->data;
    len = general_set_4_para(ctx, m, req->oad, p, req->data_len);
    if (len != 0) {
        return len;
    }
    oad = (uint16_t)((req->oad & 0xFFFF0000u) >> 16);
    index = (uint8_t)(req->oad & 0xFFu);
    attribute = (uint8_t)((req->oad & 0x00001F00u) >> 8);
    switch (oad) {
    case 0x4000:
        if (attribute == 0x02) return set_4000_time(ctx, req->oad, p);
        if (attribute == 0x05) return set_4000_limit(ctx, m, req->oad, p);
        return -DAR_RW_REJECT;
    case 0x4001: return set_4001_address(ctx, m, req->oad, p);
    case 0x4004: return set_4004_location(ctx, req->oad, p);
    case 0x4007: return set_4007_lcd(ctx, m, req->oad, p);
    case 0x400C: {
        uint8_t first, n;
        void *port = stategrid_resource_port((stategrid_context_t *)ctx);
        if (index > 5) return -DAR_OTHERS_ERROR;
        first = index ? (uint8_t)(index - 1) : 0;
        n = index ? 1 : 5;
        if (index == 0) p += 2;
        for (uint8_t i = 0; i < n; i++) {
            int dar = check_data_400c(p, (uint8_t)(first + i));
            if (dar != 0) return -dar;
            p++;
            set_param_bytes(port, (uint16_t)(SeasonDay_Para + first + i), p, 1);
            p++;
        }
        nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
        return (int)(p - (uint8_t *)req->data);
    }
    case 0x4011: return set_4011_holiday(ctx, m, req->oad, p);
    case 0x4014:
    case 0x4015:
    case 0x4016:
    case 0x4017: return set_tariff_table(ctx, m, req->oad, p);
    case 0x4112: {
        void *port = stategrid_resource_port((stategrid_context_t *)ctx);
        if (*p != 4) return -DAR_TYPE_NOT_MATCH;
        backup_param(ctx, port, req->oad, BeforSet_ActCom, 3);
        nd_mbase_active_energy_cal_word(m) = *(p + 2);
        set_static_bytes(port, nd_mb_offset_active_energy_cal_word(),
                         (uint8_t *)&nd_mbase_active_energy_cal_word(m), 1);
        record_event_simple(ctx, ActCombWrS);
        return 0;
    }
    case 0x4116: return set_4116_balance(ctx, m, req->oad, p);
    case 0x4300: return set4300(ctx, m, req->oad, p, req->data_len);
    default:     return -DAR_RW_REJECT;
    }
}

/* ----------------------------------------------------------- control SET */

int nd_obj_set_control(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = (uint8_t *)req->data;
    uint16_t oad = (uint16_t)(req->oad >> 16);
    uint8_t index = (uint8_t)(req->oad & 0xFFu);
    uint8_t attribute = (uint8_t)((req->oad & 0x00001F00u) >> 8);

    (void)row;
    (void)rsp;
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    if (oad != 0x8000 || attribute != 0x02) {
        return -DAR_RW_REJECT;
    }
    if (index > 2) {
        return -DAR_RW_REJECT;
    }
    p += (index == 0) ? 3 : 1;
    if (index != 2) {
        set_param_bytes(port, ImaxProtectValue, p, 4);
        nd_mbase_I_Prot(m) = buf_to_uint32_msb(p);
        if (index == 1) {
            return 5;
        }
        p += 5;
    }
    set_param_bytes(port, ImaxProtectTime, p, 2);
    nd_mbase_Prot_time(m) = read_u16be(p);
    if (nd_mbase_imaxmin(m) > 0) {
        nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60;
    }
    return (index == 0) ? 10 : 3;
}

/* ------------------------------------------------------------ other SET */

static int set_f10103xx(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)id;
    uint8_t tempbuf[SecurityMode_EXData_LEN] = { 0 };
    uint16_t oi, right;

    if (index > SEC_MAX) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        uint8_t count = p[1];
        if (p[0] != TYPE_array || count > SEC_MAX) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        tempbuf[0] = count;
        for (uint8_t i = 0; i < count; i++, p += 8) {
            if (f101_parse(p, &oi, &right) < 0) {
                return -DAR_OTHERS_ERROR;
            }
            f101_entry_write(&tempbuf[1 + i * 4], oi, right);
        }
    } else {
        if (f101_parse(p, &oi, &right) < 0) {
            return -DAR_OTHERS_ERROR;
        }
        get_param_bytes(port, SecurityMode_EXData, tempbuf,
                        SecurityMode_EXData_LEN);
        f101_entry_write(&tempbuf[1 + (index - 1) * 4], oi, right);
    }
    set_param_bytes(port, SecurityMode_EXData, tempbuf, SecurityMode_EXData_LEN);
    return (int)(p - buf);
}

int nd_obj_set_other(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *data = (uint8_t *)req->data;
    uint8_t *p = data;
    uint16_t oad = (uint16_t)(req->oad >> 16);
    uint8_t index = (uint8_t)(req->oad & 0xFFu);
    uint8_t attr = (uint8_t)((req->oad & 0x00001F00u) >> 8);

    (void)row;
    (void)rsp;
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    if (oad == 0xF100) {
        if (attr != 0x0E) {
            return -DAR_RW_REJECT;
        }
        set_param_bytes(port, IrAuthenTime, p + 1, 4);
        return 5;
    }
    if (oad == 0xFFFF) {
        uint8_t value;

        if (attr != 0x02) {
            return -DAR_RW_REJECT;
        }
        value = *p;
        if (value == 0) {
            nd_mbase_factor_mode(m) = false;
        } else {
#if defined(ND_FIRMWARE_SIM)
            if (value == 0xFB
                || (value == 0xAA
                    && nd_mbase_CoverOpenS_status(m) == ND_SG_EVENT_SET)) {
#else
            if ((value == 0xAA
                 || (value == 0xFB && nd_mbase_key_state(m)))
                && nd_mbase_CoverOpenS_status(m) == ND_SG_EVENT_SET) {
#endif
                nd_mbase_factor_mode(m) = true;
            } else {
                return -DAR_OTHERS_ERROR;
            }
        }
        set_static_bytes(port, nd_mbase_offset_factor_mode(),
                         (uint8_t *)&m->factor_mode, 1);
        return 1;
    }
    if (oad == 0xF101) {
        if (attr == 0x03) {
            return set_f10103xx(ctx, req->oad, data);
        }
        if (attr != 0x02 || !nd_mbase_factor_mode(m)) {
            return -DAR_RW_REJECT;
        }
        set_param_bytes(port, SecurityMode_En, p + 1, 1);
        return 2;
    }
    if (oad != 0xF300 && oad != 0xF301) {
        return -DAR_RW_REJECT;
    }
    {
        typedef struct {
            uint16_t list_base;
            uint16_t keep_off;
            uint16_t num_off;
        } lcd_sel_t;
        static const lcd_sel_t lcd_sel[2] = {
            { KeyDisplayList,
              (uint16_t)nd_mbase_offset_lcd_keydis_keep_sec(),
              (uint16_t)nd_mbase_offset_lcd_keydis_list_num() },
            { AutoDisplayList,
              (uint16_t)nd_mbase_offset_lcd_autodis_keep_sec(),
              (uint16_t)nd_mbase_offset_lcd_autodis_list_num() },
        };
        int is_auto = (oad == 0xF300);
        const lcd_sel_t *sel = &lcd_sel[is_auto];

        if (attr == 0x02) {
            uint16_t base = sel->list_base;
            uint8_t num = 1, slot = 0;

            if (index == 0) {
                num = p[1];
                p += 2;
            } else {
                slot = (uint8_t)(index - 1);
            }
            for (uint8_t i = 0; i < num; i++, slot++) {
                uint8_t len;
                unsigned short displayid;

                p += 4;
                len = (p[-1] == 0) ? 4 : 8;
                displayid = display_oad_wire_id(p, len);
                p += (len == 8) ? 11 : 6;
                if (displayid == 0) {
                    return -DAR_OTHERS_ERROR;
                }
                set_param_bytes(port, (uint16_t)(base + slot),
                                (uint8_t *)&displayid, 2);
            }
            return (int)(p - data);
        }
        if (attr == 0x03) {
            uint16_t *keep;

            if (index > 1) {
                return -DAR_OTHERS_ERROR;
            }
            keep = (uint16_t *)(void *)((uint8_t *)m + sel->keep_off);
            p++;
            uint16_t value = read_u16be(p);
            if (is_auto && (uint16_t)(value - 5u) > 15u) {
                return -DAR_BUFFER_OVERFLOW;
            }
            *keep = value;
            set_static_bytes(port, sel->keep_off, (uint8_t *)keep, 2);
            return 3;
        }
        if (attr == 0x04) {
            uint8_t *count;

            if (index != 1) {
                return (index == 0 || index == 2) ? -DAR_RW_REJECT
                                                  : -DAR_OTHERS_ERROR;
            }
            if (p[1] > 99) {
                return -DAR_RW_REJECT;
            }
            count = (uint8_t *)m + sel->num_off;
            *count = p[1];
            set_static_bytes(port, sel->num_off, count, 1);
            return 2;
        }
    }
    return -DAR_OTHERS_ERROR;
}

/* ------------------------------------------------------ parameter ACTION */

static int action_4000_broadcast(void *instance, struct mbase_control_block_t *m,
                                 const nd_dl698_object_req_t *req,
                                 nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = (uint8_t *)req->data;
    uint8_t timer_set[7], timer[7], time_js[7], i;
    uint8_t tmpbuf[3] = { 0 };
    uint16_t temp = 0;
    uint32_t Temp32A, Temp32B, Temp32C;

    rsp->no_reply = 1;
    if (SA_TYPE_GENERAL == SA_TYPE(req->sa)) {
        return -DAR_OTHERS_ERROR;
    }
    if (0x1C != *p++) {
        return -DAR_TYPE_NOT_MATCH;
    }
    int secured = (req->security_choice == 0x01);
    if (req->security_choice == 0x00
        || (secured && req->verification_choice != AUTH_SID_MAC)) {
        return -DAR_UNAUTHORIZED;
    }
    timer_set[6] = 0;
    if (!parse_datetime(p, timer_set, 2100)) {
        return -DAR_OTHERS_ERROR;
    }
    uint8_t year_off = timer_set[2];
    if (!secured && (nd_mbase_boardadjtime(m) == 0xAA)) {
        return -DAR_OTHERS_ERROR;
    }
    rtc_get_from_tm(instance, timer);
    temp = (uint16_t)(((uint16_t)timer[6] << 8) + timer[5]);
    timer[5] = (uint8_t)(temp - 2000);
    Temp32A = GetTotalSec(timer);
    mem_swap_cpy(timer_set, p + 2, 5);
    timer_set[5] = year_off;
    Temp32B = GetTotalSec(timer_set);
    uint32_t lo = Temp32A < Temp32B ? Temp32A : Temp32B;
    uint32_t hi = Temp32A < Temp32B ? Temp32B : Temp32A;
    Temp32C = hi - lo;
    if (Temp32C < nd_mbase_Limit_T_Min(m)) {
        return -DAR_OTHERS_ERROR;
    }
    if (!secured) {
        if (Temp32C > nd_mbase_Limit_T_Max(m)) {
            get_param_bytes(port, LastBroadcastTimeERR, tmpbuf, 3);
            struct tm *now = nd_sg_profile_time_mut((stategrid_context_t *)instance);
            if (tmpbuf[0] != (uint8_t)now->tm_year
                || tmpbuf[1] != (uint8_t)now->tm_mon
                || tmpbuf[2] != (uint8_t)now->tm_mday) {
                tmpbuf[0] = (uint8_t)now->tm_year;
                tmpbuf[1] = (uint8_t)now->tm_mon;
                tmpbuf[2] = (uint8_t)now->tm_mday;
                set_param_bytes(port, LastBroadcastTimeERR, tmpbuf, 3);
                nd_mbase_RTCErrS_status(m) = 1;
            }
            return -DAR_OTHERS_ERROR;
        }
        if (timer_set[3] != timer[3]) {
            return -DAR_OTHERS_ERROR;
        }
        for (i = 0; i < 3; i++) {
            get_param_bytes(port, (uint16_t)(Balance_Time + i), time_js, 2);
            time_js[2] = time_js[1];
            time_js[3] = time_js[0];
            time_js[0] = 0;
            time_js[1] = 0;
            time_js[4] = timer[4];
            time_js[5] = timer[5];
            Temp32C = GetTotalSec(time_js);
            if (Temp32C >= lo && Temp32C <= hi) {
                return -DAR_OTHERS_ERROR;
            }
        }
        nd_mbase_boardadjtime(m) = 0xAA;
    }
    return rtc_finish_set(instance, p, timer, BroadcastTimeS, 0);
}

int nd_obj_action_parameter(void *ctx, const nd_obj_row_t *row,
                            const nd_dl698_object_req_t *req,
                            nd_dl698_object_rsp_t *rsp)
{
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint16_t oad;
    uint8_t method;

    (void)row;
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    if (oad == 0x4000 && method == 127) {
        return action_4000_broadcast(ctx, m, req, rsp);
    }
    if (oad != 0x4300) {
        return -DAR_OBJECT_UNDEF;
    }
    int factory = nd_mbase_factor_mode(m);
    if (method == 0x04) {
        if (!factory) {
            return -DAR_UNAUTHORIZED;
        }
        if (para_init(ctx) < 0 || meter_clr(ctx) == 0) {
            return -DAR_OTHERS_ERROR;
        }
        return 7;
    }
    if (method == 0x03 || method == 0x05) {
        if ((method == 0x05 && (req->time_tag_valid != 1 || req->time_tag[0] == 0))
            || (method == 0x03 && time_tag_invalid(m, req))) {
            return -DAR_TIME_TAG_INVALID;
        }
        if (method == 0x05) {
            (void)event_clear_omd_add(ctx, req->oad, 0);
            nd_mbase_flag_event_clear(m) = 0x5A;
            (void)event_clr(ctx);
            record_event_simple(ctx, EventClrS);
            return 1;
        }
        if (!factory) {
            if (nd_mbase_key_state(m) == false) {
                return -DAR_UNAUTHORIZED;
            }
            record_event_simple(ctx, MeterClrS);
        }
        if (meter_clr(ctx) == 0) {
            return -DAR_OTHERS_ERROR;
        }
        return 1;
    }
    return -DAR_OBJECT_UNDEF;
}

/* ---------------------------------------------------------- control ACT */

__attribute__((noinline)) uint8_t nd_sg_relay_imax_update(struct mbase_control_block_t *m)
{
    if (nd_mbase_I_Prot(m) != 0
        && (uint32_t)abs(nd_mbase_current_l(m)) > (nd_mbase_I_Prot(m) / 10u)) {
        nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60u;
        return 1;
    }
    return 0;
}

__attribute__((noinline)) void nd_sg_relay_keep_power_on(struct mbase_control_block_t *m)
{
    uint8_t sta = (uint8_t)(nd_mbase_sta(m) | F_RemoteRelayOn);
    nd_mbase_alarmmin(m) = 0;
    nd_mbase_imaxmin(m) = 0;
    nd_mbase_limitmin(m) = 0;
    if (nd_mbase_metertype(m) & (F_RelayonAuto_En + F_ExternRelay_En)) {
        sta |= F_RemoteRelayOnDirect;
        sta &= (uint8_t)~F_RemoteRelayOnAllow;
    } else if (sta & (F_RemoteRelayOff + F_RemoteGaoJing1 + F_RemoteGaoJing0)) {
        sta |= F_RemoteRelayOnAllow;
    }
    nd_mbase_sta(m) = (uint8_t)(sta & (uint8_t)~(F_RemoteRelayOff + F_RemoteGaoJing1 + F_RemoteGaoJing0));
}

__attribute__((noinline)) void nd_sg_relay_close_cmd(struct mbase_control_block_t *m, uint8_t direct)
{
    uint8_t sta = (uint8_t)(nd_mbase_sta(m) & (uint8_t)~(F_RemoteGaoJing0 + F_RemoteGaoJing1 + F_RemoteRelayOff));
    if (direct) {
        sta |= F_RemoteRelayOnDirect;
        sta &= (uint8_t)~F_RemoteRelayOnAllow;
    } else {
        sta |= F_RemoteRelayOnAllow;
    }
    nd_mbase_sta(m) = sta;
    nd_mbase_imaxmin(m) = 0;
    nd_mbase_alarmmin(m) = 0;
}

int nd_obj_action_control(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = (uint8_t *)req->data;
    uint8_t method, relayon_type = 0, password[8];
    uint16_t oad;
    uint32_t OI, Alarm_min = 0;

    (void)row;
    (void)rsp;
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    if (oad != 0x8000 && oad != 0x8001) {
        return -DAR_RW_REJECT;
    }
    if (oad == 0x8001 || method != 0x83) {
        if (nd_mbase_mac_suspend_state(m)) {
            nd_mbase_cmd_errstate(m) = 0x8000;
            if (oad == 0x8000) {
                nd_mbase_cmd_dostate(m) = 0;
            }
            return -DAR_METER_SUSPEND;
        }
    }
    if (oad == 0x8000 ? (uint8_t)(method - 0x7Fu) > 4u
                      : (method != 0x7F && method != 0x80)) {
        return -DAR_RW_REJECT;
    }
    if (time_tag_invalid(m, req)) {
        return -DAR_TIME_TAG_INVALID;
    }
    if (oad == 0x8001) {
        uint8_t sta = nd_mbase_sta(m);

        if (method == 0x7F) {
            nd_sg_relay_keep_power_on(m);
            nd_mbase_cmd_dostate(m) = 0x0080;
        } else {
            nd_mbase_sta(m) = (uint8_t)(sta & (uint8_t)~F_RemoteRelayOn);
            nd_mbase_cmd_dostate(m) = 0x0040;
        }
        nd_mbase_cmd_errstate(m) = 0;
        save_relay_state((stategrid_context_t *)ctx);
        return 1;
    }
    if (method == 0x7F || method == 0x80) {
        uint8_t sta = nd_mbase_sta(m);

        nd_mbase_sta(m) = (method == 0x7F)
            ? (uint8_t)(sta | F_RemoteAlarm)
            : (uint8_t)(sta & (uint8_t)~F_RemoteAlarm);
        nd_mbase_cmd_errstate(m) = 0;
        nd_mbase_cmd_dostate(m) = (method == 0x7F) ? 0x0020 : 0x0010;
        return 1;
    }
    if (method == 0x81) {
        nd_mbase_cmd_dostate(m) = 0;
    }
    p += 5;
    OI = buf_to_uint32_msb(p);
    p += 5;
    if (OI != 0xF2050201u) {
        return -DAR_OTHERS_ERROR;
    }
    if (method == 0x81) {
        uint8_t sta;
        uint32_t limitmin;

        Alarm_min = (uint32_t)(*p) * 60u;
        p += 2;
        limitmin = (uint32_t)read_u16be(p) * 60u;
        nd_mbase_limitmin(m) = limitmin;
        p += 3;
        relayon_type = *p++;
        sta = nd_mbase_sta(m);
        if (sta & F_RemoteRelayOn) {
            nd_mbase_cmd_errstate(m) = (limitmin == 0) ? 0x0400 : 0x0200;
            return -DAR_OTHERS_ERROR;
        }
        if (limitmin == 0) {
            if (sta
                & (F_RemoteRelayOff + F_RemoteRelayOnAllow
                   + F_RemoteGaoJing0 + F_RemoteGaoJing1)) {
                Alarm_min = 0;
            }
            sta |= F_RemoteRelayOff;
            sta &= (uint8_t)~F_RemoteRelayOnAllow;
            nd_mbase_cmd_dostate(m) = (Alarm_min == 0) ? 0x2000 : 0x1000;
        } else {
            if (sta & (F_RemoteRelayOff + F_RemoteRelayOnAllow)) {
                nd_mbase_cmd_errstate(m) = 0x0080;
                return -DAR_OTHERS_ERROR;
            }
            Alarm_min = 0;
            sta &= (uint8_t)~(F_RemoteGaoJing1 + F_RemoteGaoJing0);
            if (relayon_type == 0) {
                sta |= F_RemoteGaoJing1;
            } else if (relayon_type == 1) {
                sta |= F_RemoteGaoJing0;
            }
            nd_mbase_cmd_dostate(m) = 0x0800;
        }
        nd_mbase_sta(m) = sta;
        nd_mbase_alarmmin(m) = Alarm_min;
        get_param_bytes(port, ImaxProtectValue, password, 4);
        nd_mbase_I_Prot(m) = buf_to_uint32_msb(password);
        get_param_bytes(port, ImaxProtectTime, password, 2);
        nd_mbase_Prot_time(m) = read_u16be(password);
        if (nd_sg_relay_imax_update(m)) {
            if (nd_mbase_cmd_dostate(m) != 0x1000) {
                nd_mbase_cmd_dostate(m) = 0x0400;
            }
        } else {
            nd_mbase_imaxmin(m) = 0;
        }
    } else {
        uint8_t sta;

        if (method == 0x83) {
            uint8_t errs = nd_mbase_password_err_cnt(m);

            get_param_bytes(port, Meter_Password, password, 8);
            if (memcmp(password, p + 3, 8) != 0 || errs >= 3) {
                if (errs < 3) {
                    nd_mbase_password_err_cnt(m) = (uint8_t)(errs + 1);
                }
                nd_mbase_cmd_errstate(m) = 0x2000;
                nd_mbase_cmd_dostate(m) = 0;
                return -DAR_UNAUTHORIZED;
            }
            nd_mbase_password_err_cnt(m) = 0;
        }
        (void)sta;
        nd_sg_relay_close_cmd(m, *p != 0);
        nd_mbase_cmd_dostate(m) = (*p == 0) ? 0x4000 : 0x8000;
        p += (method == 0x83) ? 11 : 1;
    }
    nd_mbase_cmd_errstate(m) = 0;
    nd_mbase_relay_do(m) = 0xA5;
    save_relay_state((stategrid_context_t *)ctx);
    return (method == 0x81) ? 16 : ((method == 0x83) ? 21 : 11);
}

/* ------------------------------------------------------------ other ACT */

static void xor_data(uint8_t *a, uint8_t *b, uint16_t num)
{
    for (uint16_t i = 0; i < num; i++) {
        a[i] ^= b[i];
    }
}

static int flash_load(uint8_t *dst, uint32_t addr, uint16_t len)
{
    if (addr > 0x03FFFFu) {
        return -DAR_ADDRESS_ABNORMAL;
    }
    if (addr + len > 0x03FFFFu) {
        uint32_t boundary = (addr + len > 0x040000u) ? 0x040000u : 0x03FFFFu;
        memset(dst, 0, len);
        memcpy(dst, (const void *)(uintptr_t)addr, boundary - addr);
        dst[boundary - addr] = 0x80;
    } else {
        memcpy(dst, (const void *)(uintptr_t)addr, len);
    }
    return 0;
}

static int action_file(void *instance, uint8_t *inbuf, uint8_t *outbuf)
{
    uint8_t BufA[16], RnBuf[64];
    uint8_t *p = inbuf;
    uint16_t plen = read_u16be(p + 17);
    uint16_t cc16;
    uint32_t rn_addr;
    int ret;

    if (!plen || plen > 2000 || (plen & 63u) != 0 || p[3] != 0) {
        return -DAR_RW_REJECT;
    }
    if (p[7] || p[12]) {
        return -DAR_ADDRESS_ABNORMAL;
    }
    ret = flash_load(BufA, buf_to_uint32_msb(p + 7), 16);
    if (ret < 0) return ret;
    rn_addr = buf_to_uint32_msb(p + 12);
    ret = flash_load(RnBuf, rn_addr, 64);
    if (ret < 0) return ret;
    ret = flash_load(outbuf, rn_addr, plen);
    if (ret < 0) return ret;
    xor_data(BufA, BufA + 8, 8);
    cc16 = (uint16_t)(plen / 4);
    for (uint8_t i = 1; i < 4; i++) {
        xor_data(RnBuf, RnBuf + 16 * i, 16);
        xor_data(outbuf, outbuf + cc16 * i, cc16);
    }
    return (int)software_esam_check(instance, BufA, RnBuf, outbuf, p[5],
                                    cc16, outbuf);
}

static uint8_t *f101_base(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *base = nd_sg_profile_scratch(instance);

    base[0] = 0;
    get_param_bytes(port, SecurityMode_EXData, base, SecurityMode_EXData_LEN);
    return base;
}

static __attribute__((noinline)) void f101_security_save(void *instance, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    set_param_bytes(port, SecurityMode_EXData, buf, SecurityMode_EXData_LEN);
}

static __attribute__((noinline)) uint8_t *f101_entry_find(uint8_t *entries, uint8_t count, uint16_t oi)
{
    for (uint8_t i = 0; i < count; i++, entries += 4) {
        if ((uint16_t)(entries[0] | ((uint16_t)entries[1] << 8)) == oi) {
            return entries;
        }
    }
    return NULL;
}

static __attribute__((noinline)) void f101_entry_write(uint8_t *entry, uint16_t oi,
                                                        uint16_t right)
{
    entry[0] = (uint8_t)oi;
    entry[1] = (uint8_t)(oi >> 8);
    entry[2] = (uint8_t)right;
    entry[3] = (uint8_t)(right >> 8);
}

static int f101_parse(const uint8_t *p, uint16_t *oi, uint16_t *right)
{
    if (p[0] != TYPE_structure || p[1] != 2 || p[2] != TYPE_OI
        || p[5] != TYPE_long_unsigned) {
        return -1;
    }
    *oi = read_u16be((uint8_t *)p + 3);
    *right = read_u16be((uint8_t *)p + 6);
    return 0;
}

static __attribute__((noinline)) int f101_upsert(uint8_t *base, uint16_t oi,
                                                 uint16_t right, uint8_t *changed)
{
    uint8_t *ptr = f101_entry_find(base + 1, base[0], oi);

    if (ptr != NULL) {
        if ((uint16_t)(ptr[2] | ((uint16_t)ptr[3] << 8)) == right) {
            return 0;
        }
    } else {
        if (base[0] >= SEC_MAX) {
            return -DAR_OTHERS_ERROR;
        }
        ptr = base + 1 + base[0] * 4;
        base[0]++;
    }
    f101_entry_write(ptr, oi, right);
    *changed = 1;
    return 0;
}



static int f101_m128(void *instance, uint8_t *buf)
{
    uint16_t oi;
    uint8_t *base, *ptr;

    if (buf[0] != TYPE_OI) {
        return -DAR_OTHERS_ERROR;
    }
    oi = read_u16be(buf + 1);
    base = f101_base(instance);
    if (base[0] == 0 || base[0] > SEC_MAX) {
        return -DAR_OTHERS_ERROR;
    }
    ptr = f101_entry_find(base + 1, base[0], oi);
    if (ptr == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    base[0]--;
    remove_slot(base + 1, SecurityMode_EXData_LEN - 1u, ptr);
    f101_security_save(instance, base);
    return 3;
}

static int f101_upsert_cmd(void *instance, uint8_t *buf, uint8_t is_array)
{
    uint8_t *p = buf;
    uint8_t num = 1, changed = 0;
    uint16_t obj_oi, obj_right;
    uint8_t *base;

    if (is_array) {
        if (p[0] != TYPE_array) {
            return -DAR_OTHERS_ERROR;
        }
        num = p[1];
        p += 2;
    } else if (f101_parse(p, &obj_oi, &obj_right) < 0) {
        return -DAR_OTHERS_ERROR;
    }
    base = f101_base(instance);
    if (base[0] >= (is_array ? (SEC_MAX + 1u) : SEC_MAX)) {
        return -DAR_OTHERS_ERROR;
    }
    while (num--) {
        if (is_array) {
            p += 2;
            if (p[0] != TYPE_OI || p[3] != TYPE_long_unsigned) {
                return -DAR_OTHERS_ERROR;
            }
            obj_oi = read_u16be(p + 1);
            obj_right = read_u16be(p + 4);
            p += 6;
        }
        if (f101_upsert(base, obj_oi, obj_right, &changed) < 0) {
            return -DAR_OTHERS_ERROR;
        }
    }
    if (changed) {
        f101_security_save(instance, base);
    }
    return is_array ? (int)(p - buf) : 6;
}

static int connect_failure(void *instance, struct mbase_control_block_t *m,
                           uint8_t *req_buf, nd_dl698_object_rsp_t *rsp,
                           uint8_t channel, uint8_t client_index)
{
    uint8_t temp[7];
    uint8_t *p_res;

    if (req_buf[0] != 0) {
        return -DAR_OTHERS_ERROR;
    }
    (nd_mbase_connect_timeout(m))[channel][client_index] = 0;
    (nd_mbase_esam_connect_timeout(m))[channel][client_index] = 0;
    p_res = &rsp->data[rsp->length + 2];
    *p_res++ = TYPE_date_time_s;
    rtc_get_from_tm(instance, temp);
    mem_swap_cpy(p_res, temp, 7);
    rsp->length = (uint16_t)(rsp->length + 10u);
    return 1;
}

static int esam_write_request(void *instance, uint8_t **pp, uint16_t buf_size,
                              uint8_t *buf, uint8_t *buffer, uint8_t *keybuf,
                              uint32_t *addr, uint16_t *txlen)
{
    uint8_t *p = buf + 3;
    uint8_t *end = buf + buf_size;
    uint8_t len1, len2, form;
    uint16_t decoded = 0;
    uint16_t prefix;

    if (buf_size < 4u) {
        return -DAR_OTHERS_ERROR;
    }
    form = axdr_decode(TYPE_octet_string, p, (uint16_t)(buf_size - 3u),
                       &decoded);
    p += form;
    if (decoded > 162u || (size_t)(end - p) < (size_t)decoded + 8u) {
        return -DAR_OTHERS_ERROR;
    }
    len1 = (uint8_t)decoded;
    memcpy(buffer, p, len1);
    p += len1;
    *addr = buf_to_uint32_msb(p + 1u);
    len2 = p[5];
    *txlen = read_u16be(p + 6u);
    p += 8;
    if (len2 < 2u || *txlen > 162u) {
        return -DAR_OTHERS_ERROR;
    }
    prefix = (uint16_t)(len2 - 2u);
    if ((size_t)(end - p) < (size_t)prefix + 5u
        || (uint32_t)prefix + len1 + 4u > 162u) {
        return -DAR_OTHERS_ERROR;
    }
    memcpy(keybuf, p, prefix);
    p += prefix;
    memcpy(keybuf + prefix, buffer, len1);
    memcpy(keybuf + prefix + len1, p + 1u, 4);
    p += 5;
    *pp = p;
    return write_esam(instance, *addr, keybuf, *txlen);
}

static __attribute__((noinline)) uint8_t *put_tlv(uint8_t *out, uint8_t type, const void *src,
                        uint16_t len)
{
    *out++ = type;
    out += axdr_len_encode(out, len);
    memcpy(out, src, len);
    return out + len;
}

static int oad4_mismatch(uint8_t **pp, uint32_t oad)
{
    uint8_t *p = *pp + 3;
    uint32_t value;

    value = buf_to_uint32_msb(p);
    *pp = p + 5;
    return value != oad;
}

static int ir_channel_ok(uint8_t channel, uint8_t client_index)
{
    if (client_index == 0 && channel != FR_698_CHL_IR) {
        return 0;
    }
    if (client_index == 1 && channel == FR_698_CHL_IR) {
        return 0;
    }
    return 1;
}

static int baud_params_ok(const uint8_t *p)
{
    return p[0] <= 10 && p[1] == 2 && p[2] == 8 && p[3] == 1 && p[4] == 0;
}

static unsigned short display_oad_wire_id(const uint8_t *oad1, uint8_t len)
{
    uint32_t oad_a = buf_to_uint32_msb((uint8_t *)oad1);
    uint32_t oad_b = (len == 8)
                         ? buf_to_uint32_msb((uint8_t *)(oad1 + 5)) : 0;
    const uint8_t *seq = oad1 + ((len == 8) ? 10 : 5);

    return display_oad_to_id((unsigned char *)&oad_a,
                             (unsigned char *)&oad_b, *seq, len);
}

static int store_esam_display(void *port, struct mbase_control_block_t *m,
                              uint8_t *buffer)
{
    uint32_t oad = buf_to_uint32_msb(buffer);
    uint8_t len = buffer[4];

    if (oad == 0x40020200u) {
        if (len < 5 || len > 32 || BCD_Check(&buffer[5], len) == 1) {
            return -DAR_TYPE_NOT_MATCH;
        }
        if (nd_mbase_key_state(m) == 0) {
            return -DAR_OTHERS_ERROR;
        }
        if (len < 6) {
            len = 6;
        }
        memcpy(nd_mbase_meterNo(m), &buffer[5 + len - 6], 6);
        set_static_bytes(port, (uint16_t)nd_mbase_offset_meterNo(),
                         nd_mbase_meterNo(m), 6);
        return 0;
    }
    if (oad == 0x40030200u) {
        if (len != 6) {
            return -DAR_TYPE_NOT_MATCH;
        }
        sg_param_write(port, User_Number, &buffer[5], 6);
        return 0;
    }
    if ((oad | 0x00010000u) == 0x401D0200u) {
        return (len == 3) ? 0 : -DAR_TYPE_NOT_MATCH;
    }
    return -DAR_OTHERS_ERROR;
}

__attribute__((noinline)) int nd_sg_ir_auth_step1(
    void *instance, const uint8_t *rand8, uint8_t client_index, uint8_t out_30[30])
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *buffer = nd_sg_profile_scratch(instance);
    uint8_t tmp[16];
    uint8_t *auth_buf;
    uint32_t addr;
    uint16_t txlen;
    int k1_len;

    (void)read_esam_no(instance, buffer, 162u);
    memcpy(tmp, &buffer[5], 8);
    memcpy(out_30, &buffer[7], 6);
    memcpy(&tmp[8], rand8, 8);
    auth_buf = client_index ? &tmp[8] : tmp;
    addr = client_index ? 0x80080004u : 0x80080803u;
    txlen = client_index ? 0x0008u : 0x0010u;
    k1_len = write_esam(instance, addr, auth_buf, txlen);
    if (k1_len < 0) {
        return -1;
    }
    memcpy(out_30 + 14, auth_buf, 8);
    if (write_esam(instance, 0x80360002u, out_30 + 6, 0) < 0) {
        return -1;
    }
    if (write_esam(instance, 0x80040008u, out_30 + 22, 0) < 0) {
        return -1;
    }
    nd_mbase_esam_power_close_dly(m) = 60;
    return k1_len;
}

__attribute__((noinline)) int nd_sg_ir_auth_step2(
    void *instance, const uint8_t *key8, uint32_t *timeout_sec)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[8];

    memcpy(buf, key8, 8);
    if (write_esam(instance, 0x80060001u, buf, 8) < 0) {
        return -1;
    }
    (void)sg_param_read(port, IrAuthenTime, buf, 4);
    *timeout_sec = buf_to_uint32_msb(buf) * 60u;
    return 0;
}

static __attribute__((noinline)) int action_f100(
    void *ctx, const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t method = (uint8_t)((req->oad >> 8) & 0xFFu);
    uint8_t channel = req->channel < FR_698_CHL_NUM ? req->channel : 0;
    uint8_t client_index = CA_TYPE_TER(req->ca) ? 1 : 0;
    uint8_t *buf = (uint8_t *)req->data;
    uint16_t buf_size = req->data_len;
    uint8_t *buffer = nd_sg_profile_scratch(ctx);
    uint8_t *keybuf = buffer + 164u;
    uint16_t txlen = 0;
    int rxlen = 0, ret = 0;
    uint8_t *p = buf;
    uint32_t temp = 0, addr = 0;
    uint8_t *out = rsp->data;

    if ((method == 0x0B || method == 0x0C)
        && !ir_channel_ok(channel, client_index)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (method) {
    case 0x03: {
        uint16_t key_len;
        if (buf_size < 5u) {
            return -DAR_OTHERS_ERROR;
        }
        addr = buf_to_uint32_lsb(buf + 1u);
        p = buf + 5u;
        p += axdr_decode(TYPE_octet_string, p,
                         (uint16_t)(buf_size - 5u), &txlen);
        if ((uint16_t)(txlen - 2u) > 160u
            || (size_t)(buf + buf_size - p) < (size_t)txlen) {
            return -DAR_OTHERS_ERROR;
        }
        key_len = read_u16be(p);
        p += txlen;
        if ((uint16_t)(key_len - 2u) > 158u) {
            return -DAR_OTHERS_ERROR;
        }
        txlen = key_len;
        rxlen = read_esam_data(ctx, addr, &keybuf[2], txlen);
        if (rxlen < 0) {
            return -DAR_OTHERS_ERROR;
        }
        out = put_tlv(out + 2, TYPE_octet_string, &keybuf[2],
                      (uint16_t)rxlen);
        rsp->length = (uint16_t)(out - rsp->data);
        return (int)(p - buf);
    }
    case 0x04:
    case 0x09:
        ret = esam_write_request(ctx, &p, buf_size, buf, buffer, keybuf,
                                 &addr, &txlen);
        if (ret < 0) {
            return -DAR_OTHERS_ERROR;
        }
        if (method == 0x04) {
            ret = store_esam_display(port, m, buffer);
            return (ret < 0) ? ret : (int)(p - buf);
        }
        if ((addr & 0x00000700u) == 0x00000700u) {
            nd_mbase_AuthOn(m) = (0 < read_esam_info(ctx, buffer,
                                        162u, 0x08))
                                     ? buffer[0] : 0;
        }
        return (int)(p - buf);
    case 0x05:
        return connect_failure(ctx, m, buf, rsp, channel, client_index);
    case 0x07: {
        keybuf[0] = TYPE_octet_string;
        keybuf[1] = 16;
        memset(&keybuf[2], 0, 45);
        (void)read_esam_info(ctx, &keybuf[2], 45, 0x04);
        sg_param_write(port, BeforSet_KeyVer, keybuf, 18);
        rxlen = esam_key_updata(ctx, buf + 3,
                                buf_size > 3u
                                    ? (uint16_t)(buf_size - 3u) : 0u);
        if (rxlen > 0) {
            nd_mbase_key_state(m) = get_key_status(ctx);
            send_event_mesg_pro(ctx, NULL, SecretKeyWrS, NULL, 1);
            return rxlen + 3;
        }
        return 0;
    }
    case 0x0B: {
        uint8_t ir30[30];
        if (nd_sg_ir_auth_step1(ctx, p + 2, client_index, ir30) < 0) {
            return -DAR_OTHERS_ERROR;
        }
        static const uint8_t ir_lens[4] = { 6, 8, 8, 8 };
        uint8_t off = 0;
        *out++ = 0;
        *out++ = 1;
        *out++ = TYPE_structure;
        *out++ = 4;
        for (uint8_t i = 0; i < 4; i++) {
            out = put_tlv(out, (i == 3) ? TYPE_RN : TYPE_octet_string,
                          ir30 + off, ir_lens[i]);
            off += ir_lens[i];
        }
        rsp->length = (uint16_t)(out - rsp->data);
        return 10;
    }
    case 0x0C:
        if (nd_sg_ir_auth_step2(ctx, p + 2, &temp) < 0) {
            return -DAR_OTHERS_ERROR;
        }
        if (client_index) {
            nd_mbase_term_auth_timeout(m) = temp;
            (void)stategrid_dl698_disconnect_all_channel(ctx, client_index);
        } else {
            nd_mbase_infrared_auth_timeout(m) = temp;
            (void)stategrid_dl698_disconnect(ctx, client_index, channel);
        }
        return 10;
    default:
        return -DAR_RW_REJECT;
    }
}

static void set_baud_persist(void *port, struct mbase_control_block_t *m,
                             uint16_t off, uint8_t chg_mask, uint8_t val)
{
    uint8_t *dst = (uint8_t *)m + off;
    if (*dst != val) {
        *dst = val;
        nd_mbase_baud_chg(m) = chg_mask;
        set_static_bytes(port, off, dst, 1);
    }
}

int nd_obj_action_other(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *buf = (uint8_t *)req->data;
    uint8_t method;
    uint16_t oad, pageid = 0;
    int16_t complen;
    uint8_t *p = buf;
    uint32_t temp = 0, displayid = 0;
    uint8_t *ptr_tmp = nd_sg_profile_scratch(ctx);
    uint8_t *out = rsp->data;
    uint8_t channel = req->channel < FR_698_CHL_NUM ? req->channel : 0;
    uint8_t client_index = CA_TYPE_TER(req->ca) ? 1 : 0;

    (void)row;
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    if (m == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    switch (oad) {
    case 0xF001:
        if (method != 0x0a) {
            return -DAR_OTHERS_ERROR;
        }
        complen = (int16_t)action_file(ctx, p, ptr_tmp);
        if (complen <= 0) {
            return -DAR_OTHERS_ERROR;
        }
        out += 2;
        *out++ = TYPE_structure;
        *out++ = 1;
        out = put_tlv(out, TYPE_octet_string, ptr_tmp, (uint16_t)complen);
        rsp->length = (uint16_t)(out - rsp->data);
        return 22;
    case 0xF100:
        return action_f100(ctx, req, rsp);
    case 0xF101:
        switch (method) {
        case 1:
            if (*p != TYPE_integer) {
                return -DAR_OTHERS_ERROR;
            }
            memset(ptr_tmp, 0, SecurityMode_EXData_LEN);
            (void)sg_param_write(port, SecurityMode_EXData, ptr_tmp,
                                 SecurityMode_EXData_LEN);
            return 2;
        case 127: return f101_upsert_cmd(ctx, buf, 0);
        case 128: return f101_m128(ctx, buf);
        case 129: return f101_upsert_cmd(ctx, buf, 1);
        default: return -DAR_RW_REJECT;
        }
    case 0xF201:
    case 0xF205:
    case 0xF207: {
        uint32_t want = ((uint32_t)oad << 16) | 0x0201u;
        if (method != 127) {
            return -DAR_RW_REJECT;
        }
        if (oad4_mismatch(&p, want)) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (oad == 0xF201) {
            if (!baud_params_ok(p)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_baud_chg(m) = 0;
            set_baud_persist(port, m, (uint16_t)nd_mbase_offset_Baut_rs485(),
                             0x01, *p);
        } else if (oad == 0xF205) {
            if (*p > 1) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_relay_ctl_mode(m) = *p;
        } else {
            if (*p != F_PortSec && *p != F_PortTouCut) {
                return -DAR_OTHERS_ERROR;
            }
            nd_mbase_MulPortMode(m) = *p;
            opreate_second_pluse(
                (F_PortTouCut == *p) ? 3 : 1);
        }
        return (oad == 0xF201) ? 15 : 9;
    }
    case 0xF202:
        return (method == 127) ? -DAR_COMM_SPEED_CANNOT_CHANGE : -DAR_RW_REJECT;
    case 0xF209:
        if (method != 128) {
            return -DAR_RW_REJECT;
        }
        temp = buf_to_uint32_msb(buf + 3);
        p = buf + 8;
        if (*p > 10) {
            return -DAR_COMM_SPEED_CANNOT_CHANGE;
        }
        if (temp != 0xF2090201u && temp != 0xF20902FDu) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (!baud_params_ok(p)) {
            return -DAR_COMM_SPEED_CANNOT_CHANGE;
        }
        nd_mbase_baud_chg(m) = 0;
        if (temp == 0xF20902FDu) {
            if (channel != FR_698_CHL_PLC) {
                return -DAR_RW_REJECT;
            }
            if (nd_mbase_Baut_plc_neg(m) != *p) {
                nd_mbase_Baut_plc_neg(m) = *p;
                nd_mbase_baud_chg(m) = 0x04;
            }
        } else {
            set_baud_persist(port, m, (uint16_t)nd_mbase_offset_Baut_plc(),
                             0x02, *p);
        }
        return 13;
    case 0xF300:
    case 0xF301:
        switch (method) {
        case 0x03:
        case 0x04: {
            uint8_t n, key;

            if (oad == 0xF300) {
                return -DAR_RW_REJECT;
            }
            if (p[0] != 0) {
                return -DAR_TYPE_NOT_MATCH;
            }
            n = nd_mbase_lcd_keydis_list_num(m);
            key = nd_mbase_KeyPtr(m);
            if (n == 0) {
                key = 0;
            } else if (method == 0x03) {
                key = (key >= (uint8_t)(n - 1)) ? 0 : (uint8_t)(key + 1);
            } else {
                key = (key == 0) ? (uint8_t)(n - 1) : (uint8_t)(key - 1);
            }
            nd_mbase_KeyPtr(m) = key;
            (void)sg_param_read(port, (uint16_t)(KeyDisplayList + key),
                                (uint8_t *)&pageid, 2);
            if (pageid == 0xFFFF) {
                pageid = 0xFFFE;
            }
            nd_mbase_Page_ID(m) = pageid;
            nd_mbase_AutoInv(m) =
                (uint32_t)(nd_mbase_lcd_keydis_keep_sec(m) + 1);
            nd_mbase_BackLightTmr(m) = 60;
            return 1;
        }
        case 0x05:
        case 0x06: {
            uint8_t plen;

            if (method == 0x05) {
                p += 2;
                if (*p != TYPE_CSD || (p[1] != 0 && p[1] != 1)) {
                    return -1;
                }
                plen = p[1] ? 8 : 4;
                p += 2;
                displayid = display_oad_wire_id(p, plen);
                p += (plen == 8) ? 12 : 7;
                if (displayid == 0) {
                    return -DAR_BUFFER_OVERFLOW;
                }
                nd_mbase_Page_ID(m) = displayid;
            } else {
                nd_mbase_AutoPtr(m) = 0xFF;
                nd_mbase_Page_ID(m) = 0xFFFF;
                p++;
            }
            nd_mbase_AutoInv(m) = read_u16be(p) + 1u;
            p += 2;
            if (method == 0x05) {
                nd_mbase_BackLightTmr(m) =
                    (uint32_t)(nd_mbase_lcd_checkdis_keep_sec(m) + 1);
            } else if ((nd_mbase_AutoInv(m) > 30) ||
                       (nd_mbase_AutoInv(m) == 0)) {
                nd_mbase_BackLightTmr(m) = 5;
            } else {
                nd_mbase_BackLightTmr(m) = nd_mbase_AutoInv(m);
            }
            return (int)(p - buf);
        }
        default:
            return -DAR_RW_REJECT;
        }
    default:
        return -DAR_RW_REJECT;
    }
    return -DAR_RW_REJECT;
}
