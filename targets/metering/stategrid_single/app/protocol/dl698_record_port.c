#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"

#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"

#include <stdbool.h>
#include <string.h>

#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/core/utils/utils.h"


#include "components/profiles/stategrid_single/include/message.h"
#include "components/core/ports/record_storage.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
typedef struct record_pkg_extra {
    uint8_t dialect;        /* 0 = 698 A-XDR, 1 = 645 wire */
    const uint16_t *caplen; /* 645 column capture lengths */
} record_pkg_extra_t;

#define ND_RECORD_645_EMPTY 300

/* The 698 adapter decodes the RSD/RCSD selection and owns the response
 * framing; this file only performs the selection it decoded: mapping the
 * capture OADs onto stored records and writing the record package. It sees
 * decoded values and the core ports, never protocol wire structures. */

/* A-XDR tags the record package writes or checks. Kept local so this file
 * does not include the protocol codec headers. */
#define ND_RECORD_TAG_NULL 0x00u
#define ND_RECORD_TAG_DATE_TIME_S 0x1cu
#define ND_RECORD_TAG_DOUBLE_LONG_UNSIGNED 0x06u
#define ND_RECORD_MAX_UNIT_SIZE 2048u

/* OAD field extraction; the OAD stays the wire key in the request. */
#define record_oad_class(oad) ((uint8_t)(((oad) & 0xF0000000u) >> 28))
#define record_oad_attribute(oad) ((uint8_t)(((oad) & 0x00001F00u) >> 8))
#define record_oad_index(oad) ((uint8_t)((oad) & 0x000000FFu))
#define record_oad_oi(oad) ((uint16_t)(((oad) & 0xFFFF0000u) >> 16))
#define record_oad_schem(oad) ((uint8_t)(0x07u & (uint8_t)((oad) >> 13)))

//检查搜索的关联对象是否存在
uint8_t check_capture_exist(uint32_t rcsd_req, uint32_t rcsd_src)
{
    if (rcsd_req == rcsd_src)
    {
        return true;
    }

    uint8_t type = record_oad_class(rcsd_req);
    uint8_t attr_req = record_oad_attribute(rcsd_req);
    uint8_t attr_src = record_oad_attribute(rcsd_src);
    uint8_t index_req = record_oad_index(rcsd_req);
    uint8_t index_src = record_oad_index(rcsd_src);
    uint16_t oi_req = record_oad_oi(rcsd_req);

    if (type == 0) //电能
    {
        if (index_req > 13) return false;
        if (!(((attr_req == 2) || (attr_req == 4)) &&
              ((attr_src == 2) || (attr_src == 4)))) return false;
    }
    else if (type == 2) //变量
    {
        if (!(((oi_req >= 0x2000) && (oi_req <= 0x2006)) || (oi_req == 0x200A)))
            return false;
        if ((attr_req != 2) || (attr_src != 2)) return false;
    }
    else
    {
        return false;
    }

    if ((oi_req != record_oad_oi(rcsd_src)) ||
        (record_oad_schem(rcsd_req) != record_oad_schem(rcsd_src)))
    {
        return false;
    }

    if (type == 2)
    {
        uint8_t index_limit = (oi_req <= 0x2003) ? 1 : 2;
        if (index_req > index_limit) return false;
    }

    return (index_req == index_src) || (index_src == 0);
}

typedef struct record_pkg_call {
    void *instance;
    nd_dl698_record_ctx_t *ctx;
    uint8_t *src;
    uint32_t *rcsd_req;
    uint32_t *rcsd_src;
    const uint16_t *caplen;
    uint8_t d645;
} record_pkg_call_t;

static int record_format_call(record_pkg_call_t *a, uint8_t *tmpbuf,
                              uint8_t *src, uint32_t req, uint32_t src_oad,
                              enum format_conversion_mode op)
{
    if (a->d645) {
        return record_change_format_645(a->instance, tmpbuf, src, req,
                                        src_oad, op);
    }
    return nd_record_storage_change_format(a->ctx->record_storage, tmpbuf,
                                           src, req, src_oad, op);
}

static int record_value_len(record_pkg_call_t *a, uint8_t *tmpbuf,
                            uint8_t *src, uint32_t req)
{
    int len = record_format_call(a, tmpbuf, src, req, 0,
                                 ND_RECORD_GET_STORE_LEN);
    if (len < 0) {
        len = nd_size(a->instance, tmpbuf, req);
    }
    return len;
}

//协议列选打包    rcsd_req:列选oad，   rcsd_src：原关联对象oad，
//mode：0，不拷贝数据，只计算长度   1，  解析数据，并返回长度
static int record_data_package_01(record_pkg_call_t *a, uint8_t *des,
                                  uint8_t mode)
{
    uint8_t *p_des = des, *p_src = a->src;
    uint8_t *tmpbuf =
        ((stategrid_context_t *)a->instance)->work.work.record.capture_value;
    uint8_t d645 = a->d645;
    uint32_t req_count = a->rcsd_req[0];
    uint32_t src_count = a->rcsd_src[0];
    for (uint32_t i = 1; i <= req_count; i++) {
        p_src = a->src;
        uint32_t k;
        int single_len;
        for (k = 1; k <= src_count; k++) {
            if (check_capture_exist(a->rcsd_req[i], a->rcsd_src[k])) {
                single_len = record_value_len(a, tmpbuf, p_src, a->rcsd_req[i]);
                if (single_len > 0) {
                    uint32_t n = 0;
                    while (n < (uint32_t)single_len && p_src[n] == 0xff) n++;
                    if (n >= (uint32_t)single_len) {
                        if (d645) {
                            uint16_t flen = a->caplen ? a->caplen[i] : 0;
                            if (mode) memset(p_des, 0xFF, flen);
                            p_des += flen;
                        } else {
                            if (mode) p_des[0] = ND_RECORD_TAG_NULL;
                            p_des++;
                        }
                        p_src += single_len;
                    } else {
                        const uint8_t *srcbuf = tmpbuf;
                        int orig_len = record_format_call(
                            a, tmpbuf, p_src, a->rcsd_req[i], a->rcsd_src[k],
                            ND_RECORD_READ);
                        if (orig_len < 0) {
                            orig_len = single_len;
                            srcbuf = p_src;
                        }
                        if (mode) memcpy(p_des, srcbuf, (size_t)orig_len);
                        p_des += orig_len;
                        p_src += single_len;
                    }
                } else {
                    if (mode) p_des[0] = ND_RECORD_TAG_NULL;
                    p_des++;
                    p_src++;
                }
                break;
            }
            int single_len2 = record_value_len(a, tmpbuf, p_src, a->rcsd_src[k]);
            p_src += (single_len2 > 0) ? single_len2 : 1;
        }
        if (k > src_count) {
            if (d645) {
                int orig_len = record_change_format_645(a->instance, tmpbuf,
                    p_src, a->rcsd_req[i], 0, ND_RECORD_GET_ORIGINAL_LEN);
                if (orig_len < 0) orig_len = a->caplen ? a->caplen[i] : 0;
                if (mode) memset(p_des, 0xFF, (uint16_t)orig_len);
                p_des += orig_len;
            } else {
                if (mode) p_des[0] = ND_RECORD_TAG_NULL;
                p_des++;
            }
        }
    }
    return (int)(p_des - des);
}

int nd_record_package_01_dialect(void *instance, uint8_t *des, uint8_t *src,
                                 uint32_t *req, uint32_t *rsrc,
                                 uint16_t *caplen, uint8_t mode, uint8_t dialect)
{
    record_pkg_call_t a = { instance, NULL, src, req, rsrc, caplen, dialect };
    return record_data_package_01(&a, des, mode);
}

static int record_response_null(uint8_t *resbuf)
{
    resbuf[0] = 0;
    return 1;
}

static int record_empty_result(uint8_t *buf, uint8_t d645)
{
    return d645 ? -ND_RECORD_645_EMPTY : record_response_null(buf);
}

//rcsd请求的方案号处理，返回方案号
static __attribute__((noinline)) uint8_t rcsd_req_schem_pro(uint32_t oad, uint32_t *rcsd_req)
{
    uint8_t i, schemNo = 0;
    if((oad&0xFFFF0000) != 0x50020000)
        return 0;
    uint32_t n = *rcsd_req;
    uint8_t idx = 1;
    for(i = 2; i <= n; i++ )
    {
        uint16_t oi = record_oad_oi(*(rcsd_req + i));
        if((0x2021 != oi) && (0x2023 != oi))
        {
            idx = i;
            break;
        }
    }
    schemNo = record_oad_schem(*(rcsd_req + idx));
    for(i = 1; i <= n; i++ )
    {
        uint16_t oi = record_oad_oi(*(rcsd_req + i));
        if((0x2021 == oi) || (0x2023 == oi))
            *(rcsd_req + i) |= (schemNo << 13);
    }
    return schemNo;
}

//协议筛选该条记录是否符合检索时间区间或时间点，主要用于非周期性的时间检索
//入参src:记录内容            non_period
//0: 不满足检索范围的
//1: 方法1按时间检索条件满足
//2: 方法2按时间检索条件满足,或无需协议层筛选的都返回2;
static uint8_t record_select_time_check(uint8_t *src, uint8_t non_period,
                                        const nd_dl698_record_req_t *req)
{
    if (!non_period || ((req->mode != 2) && (req->mode != 3)))
    {
        return 2;
    }

    uint8_t *p = src + ((req->mode == 2) ? 6 : 11);
    uint32_t cur_data = buf_to_uint32_msb((uint8_t *)p);
    uint32_t row_start = req->start_mark;
    uint32_t row_end = req->end_mark;

    if ((req->selector == 1) && (cur_data == row_start) && (cur_data == row_end))
    {
        return 1;
    }
    if ((req->selector == 2) && (cur_data >= row_start) && (cur_data <= row_end))
    {
        return 2;
    }
    return 0;
}

//获取间隔搜索的基值
static uint32_t record_interval_basic_value(uint8_t *src,
                                            const nd_dl698_record_req_t *req,
                                            uint32_t interval_special)
{
    uint32_t value = 0xffffffffU;

    if ((req->mode == 2) || (req->mode == 3))
    {
        uint8_t *p = src + ((req->mode == 2) ? 5
                            : ((src[11] == 0xff) ? 6 : 10));
        if ((*p == ND_RECORD_TAG_DATE_TIME_S) && (interval_special == 0))
        {
            value = buf_to_uint32_msb((uint8_t *)(p + 1));
        }
    }
    else if (req->mode == 0x01)
    {
        if (*src == ND_RECORD_TAG_DOUBLE_LONG_UNSIGNED)
        {
            value = buf_to_uint32_msb(src + 1);
        }
    }

    return value;
}

//读记录型数据打包
static int record_data_package(nd_dl698_record_ctx_t *ctx,
                               const nd_dl698_record_req_t *req,
                               uint32_t *rcsd_req,
                               const record_pkg_extra_t *ex)
{
    uint8_t *buf = req->out;
    uint16_t buf_size = req->capacity;
    uint32_t record_save_index = 0;
    struct circular_info_t circular_info;
    circular_info.unit_size = 0;
    circular_info.read_ptr = 0;
    circular_info.curr_num = 0;
    circular_info.valid_num = 0;
    circular_info.start_mark = 0;
    circular_info.end_mark = 0;
    circular_info.mode = 0;
    uint32_t *rcsd_src =
        ((stategrid_context_t *)ctx->instance)->work.work.record.captures;
    uint16_t i, read_num, number = 0;
    uint16_t one_len = 0, prev_len = 0, len = 0;
    uint8_t count = 0, rcsd_schem = 0, non_period = 0, check_result = 0;
    uint32_t oad_schem = 0, value = 0;
    uint32_t interval = req->interval;
    uint32_t interval_special = req->interval_special;
    uint8_t d645 = ex ? ex->dialect : 0;
    record_pkg_call_t call = {
        ctx->instance, ctx, ctx->apdu_cache, rcsd_req, rcsd_src,
        ex ? ex->caplen : NULL, d645
    };
    uint8_t *p = d645 ? buf : buf + 3;
    uint8_t attr = record_oad_attribute(req->oad);
    uint16_t oi = record_oad_oi(req->oad);
    int ret;

    if (!d645) {
        ret = check_record_table_oad__support(ctx->instance, req->oad);
        if (ret < 0) return -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;
        if ((0x3005 == oi) && (attr != 7)) return record_response_null(buf);
        rcsd_schem = rcsd_req_schem_pro(req->oad, rcsd_req);
    }
    oad_schem = req->oad | (rcsd_schem << 13);
    ret = nd_record_storage_save_index(ctx->record_storage, oad_schem,
                                       &record_save_index);
    if (ret < 0) return -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;

    non_period = (oi < 0x5001u) || (oi > 0x5007u) || (oi == 0x5005u);
    circular_info.start_mark = req->start_mark;
    circular_info.end_mark = req->end_mark;
    circular_info.mode = req->mode;

    if (req->selector == 1 || req->selector == 2 || req->selector == 9) {
        int timed = (req->mode == 2) || (req->mode == 3);
        if ((req->selector != 9) && (1 == non_period) && timed) {
            interval = 0;
            circular_info.mode = 0;
        }
        (void)nd_log_output_port(ctx->resource, record_save_index,
                                 ctx->apdu_cache, 1, &circular_info);
        if (req->selector != 9) {
            circular_info.mode = req->mode;
            if ((0 == non_period) && (req->selector == 1) && timed
                && circular_info.valid_num > 1) {
                circular_info.valid_num = 1;
            }
        } else {
            if (req->last_no == 0) {
                return d645 ? -ND_RECORD_645_EMPTY
                            : -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
            }
            if (req->last_no > circular_info.valid_num) {
                return record_empty_result(buf, d645);
            }
            circular_info.curr_num = (uint16_t)(circular_info.valid_num - req->last_no);
            circular_info.valid_num = (uint16_t)(circular_info.curr_num + 1);
        }
    }

    if ((circular_info.unit_size >
         (d645 ? (int)(cache_max - 500) : (int)ND_RECORD_MAX_UNIT_SIZE)) ||
        (circular_info.valid_num == 0)) {
        return record_empty_result(buf, d645);
    }

    get_capture_list(ctx->instance, oad_schem, rcsd_src, 3);
    check_result = 0;
    read_num = circular_info.valid_num;
    if (interval_special) interval = interval_special;
    for (i = circular_info.curr_num; i < read_num; i++) {
        nd_platform_watchdog_kick(ctx->platform);
        ret = nd_log_output_port(ctx->resource, record_save_index,
                                 ctx->apdu_cache, circular_info.unit_size,
                                 &circular_info);
        if (ret < 0) return -ND_DL698_RECORD_DAR_OTHERS_ERROR;
        one_len = (uint16_t)record_data_package_01(&call, p + len, 0);
        int emit = 0;
        if (interval > 0) {
            value = record_interval_basic_value(ctx->apdu_cache, req, interval_special);
            if (number == 0) circular_info.start_mark = value;
            if (value >= circular_info.start_mark) {
                uint32_t delta = value - circular_info.start_mark;
                uint32_t q = delta / interval;
                uint32_t rem = delta - q * interval;
                circular_info.start_mark = value + (interval - rem);
                if (rem == 0) emit = 1;
            }
        } else {
            check_result = record_select_time_check(ctx->apdu_cache, non_period, req);
            if (check_result > 0) {
                if ((check_result == 1) && (number >= 1)) {
                    len = (uint16_t)(len - prev_len);
                    number = 0;
                }
                emit = 1;
            }
        }
        if (emit) {
            if ((uint32_t)(p - buf) + len + one_len > buf_size) {
                break;
            }
            one_len = (uint16_t)record_data_package_01(&call, p + len, 1);
            len = (uint16_t)(len + one_len);
            prev_len = one_len;
            number++;
        }
    }

    if (d645) return (int)len;
    count = axdr_len_encode(buf, number);
    if ((uint32_t)(p - buf) + len + count > buf_size) {
        return -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
    }
    if (count < 3) ndv_move_buffer(p, buf + count, len);
    len = (uint16_t)(len + count);
    return (int)len;
}

int nd_record_645_package(void *instance, uint8_t *scratch, uint32_t oad,
                          uint16_t last_no, const uint32_t *columns,
                          uint8_t rcsd_n, const uint16_t *caplen, uint8_t *out)
{
    uint32_t rcsd_req[51];
    record_pkg_extra_t ex = { 1, caplen };

    if (rcsd_n > 50) return -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
    nd_dl698_record_ctx_t ctx = {
        instance, instance, instance, instance, scratch, 0, NULL
    };
    nd_dl698_record_req_t req = {
        oad, 9, 0, last_no, 0, 0xFFFFFFFFu, 0, 0, columns, rcsd_n, out,
        (uint16_t)(cache_max - 500u)
    };
    rcsd_req[0] = rcsd_n;
    if (rcsd_n > 0) {
        memcpy(&rcsd_req[1], columns, (size_t)rcsd_n * sizeof(rcsd_req[0]));
    }
    return record_data_package(&ctx, &req, rcsd_req, &ex);
}

static __attribute__((noinline)) int record_port_read_multi(
    nd_dl698_record_ctx_t *binding, const nd_dl698_record_req_t *req)
{
    uint32_t rcsd_req[ND_DL698_RECORD_MAX_RCSD + 1];

    if (req->rcsd_n == 0)
    {
        rcsd_req[0] = 0;
        (void)get_capture_list(binding->instance, req->oad, rcsd_req, 3);
        if (rcsd_req[0] > ND_DL698_RECORD_MAX_RCSD)
        {
            return -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        }
    }
    else
    {
        rcsd_req[0] = req->rcsd_n;
        memcpy(&rcsd_req[1], req->rcsd,
               (size_t)req->rcsd_n * sizeof(rcsd_req[0]));
    }
    return record_data_package(binding, req, rcsd_req, NULL);
}

static int record_port_finish(int ret, nd_dl698_record_rsp_t *rsp)
{
    if (ret < 0)
    {
        rsp->dar = (int16_t)-ret;
        return -1;
    }
    rsp->length = (uint16_t)ret;
    return 0;
}

int dl698_record_port_read_one(void *ctx, const nd_dl698_record_req_t *req,
                               nd_dl698_record_rsp_t *rsp)
{
    nd_dl698_record_ctx_t *binding = (nd_dl698_record_ctx_t *)ctx;
    uint32_t rcsd_one[2];

    rsp->length = 0;
    rsp->dar = 0;
    if ((req->rcsd_n != 1u) || (req->rcsd == NULL))
    {
        rsp->dar = ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        return -1;
    }
    rcsd_one[0] = 1u;
    rcsd_one[1] = req->rcsd[0];
    return record_port_finish(
        record_data_package(binding, req, rcsd_one, NULL), rsp);
}

static int record_port_read(void *ctx, const nd_dl698_record_req_t *req,
                            nd_dl698_record_rsp_t *rsp)
{
    nd_dl698_record_ctx_t *binding = (nd_dl698_record_ctx_t *)ctx;
    int ret;

    rsp->length = 0;
    rsp->dar = 0;

    if ((req->rcsd_n > ND_DL698_RECORD_MAX_RCSD)
        || ((req->rcsd_n > 0) && (req->rcsd == NULL)))
    {
        rsp->dar = ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        return -1;
    }

    ret = record_port_read_multi(binding, req);
    if (((req->oad & 0xF0000000u) == 0x30000000u)
        && (ret != -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST)
        && !((record_oad_oi(req->oad) == 0x3005u)
             && (record_oad_attribute(req->oad) != 7u)))
    {
        (void)stategrid_report_3320_list_confirmed(binding->instance,
                                                   binding->channel,
                                                   req->oad, 0);
    }
    return record_port_finish(ret, rsp);
}

static int record_port_captures(void *ctx, uint32_t oad, uint32_t *list,
                                uint16_t capacity)
{
    nd_dl698_record_ctx_t *binding = (nd_dl698_record_ctx_t *)ctx;
    uint32_t captures[ND_DL698_RECORD_MAX_RCSD + 1];

    if ((list == NULL) || (capacity == 0u)) {
        return -1;
    }
    captures[0] = 0;
    (void)get_capture_list(binding->instance, oad, captures, 3);
    if (captures[0] > ND_DL698_RECORD_MAX_RCSD) {
        return -1;
    }
    if (captures[0] > capacity) {
        return -1;
    }
    memcpy(list, &captures[1], (size_t)captures[0] * sizeof(list[0]));
    return (int)captures[0];
}

static const nd_dl698_record_port_t record_port = {
    .read = record_port_read,
    .captures = record_port_captures,
};

const nd_dl698_record_port_t *dl698_record_port(void)
{
    return &record_port;
}

int nd_record_storage_save_index(void *ctx, uint32_t oad,
                                uint32_t *index)
{
    struct record_storage_id_info_t info;

    if ((ctx == NULL) || (index == NULL)) {
        return -1;
    }
    if (get_record_id_info((stategrid_context_t *)ctx, oad, &info) < 0) {
        return -1;
    }
    *index = info.save_index;
    return 0;
}

int nd_record_storage_change_format(void *ctx, uint8_t *des,
                                    const uint8_t *src, uint32_t oad_req,
                                    uint32_t oad_src, int mode)
{
    if (ctx == NULL) {
        return -1;
    }
    return record_change_format((stategrid_context_t *)ctx, des, (uint8_t *)src,
                                oad_req, oad_src,
                                (enum format_conversion_mode)mode);
}

int nd_record_storage_clear_program_list(void *ctx, void *pipeline,
                                         void *mesg)
{
    if (ctx == NULL) {
        return -1;
    }
    return MeterWr_obj_list_clear((stategrid_context_t *)ctx,
                                  (void *)pipeline,
                                  (struct message_t *)mesg);
}

int nd_record_storage_trigger_645_record(void *ctx, uint32_t di,
                                         uint8_t tag)
{
    if (ctx == NULL) {
        return -1;
    }
    return trigger_MeterWr645_record((stategrid_context_t *)ctx, di, tag);
}
