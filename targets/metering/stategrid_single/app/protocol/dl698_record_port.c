#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"

#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"

#include <stdbool.h>
#include <string.h>

#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/protocol/dl698/nd698_types.h"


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
static __attribute__((noinline)) uint8_t record_oad_class(uint32_t oad)
{
    return (uint8_t)((oad & 0xF0000000u) >> 28);
}

static uint8_t record_oad_attribute(uint32_t oad)
{
    return (uint8_t)((oad & 0x00001F00u) >> 8);
}

static uint8_t record_oad_index(uint32_t oad)
{
    return (uint8_t)(oad & 0x000000FFu);
}

static uint16_t record_oad_oi(uint32_t oad)
{
    return (uint16_t)((oad & 0xFFFF0000u) >> 16);
}

static uint8_t record_oad_schem(uint32_t oad)
{
    return (uint8_t)(0x07u & (uint8_t)(oad >> 13));
}

static uint32_t record_u32_msb(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
           | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/* A-XDR length form for the package count; same bytes as the protocol codec. */
static __attribute__((noinline)) uint8_t record_len_encode(uint8_t *buf, uint16_t len)
{
    if (len < 128)
    {
        buf[0] = (uint8_t)len;
        return 1;
    }
    if (len < 256)
    {
        buf[0] = 0x81;
        buf[1] = (uint8_t)len;
        return 2;
    }
    buf[0] = 0x82;
    buf[1] = (uint8_t)(len >> 8);
    buf[2] = (uint8_t)len;
    return 3;
}

/* Forward copy used when the count header is shorter than its reserve. */
static void record_move(uint8_t *dst, const uint8_t *src, uint16_t len)
{
    while (len-- > 0)
    {
        *dst++ = *src++;
    }
}

static uint8_t frz_non_period_type_judge(uint16_t oi)
{
    return (oi < 0x5001u) || (oi > 0x5007u) || (oi == 0x5005u);
}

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

static __attribute__((noinline)) int record_package_fill(uint8_t *des, int mode, uint8_t value, uint16_t len)
{
    if (mode) memset(des, value, len);
    return len;
}

static int record_change(void *instance, nd_dl698_record_ctx_t *ctx,
                         uint8_t *tmpbuf, uint8_t *src, uint32_t req,
                         uint32_t src_oad, int mode, uint8_t d645)
{
    if (d645) {
        return record_change_format_645(instance, tmpbuf, src, req, src_oad,
                                        (enum format_conversion_mode)mode);
    }
    return nd_record_storage_change_format(ctx->record_storage, tmpbuf, src,
                                           req, src_oad, mode);
}

static int record_value_len(void *instance, nd_dl698_record_ctx_t *ctx,
                            uint8_t *tmpbuf, uint8_t *src, uint32_t req,
                            uint8_t d645)
{
    int len = record_change(instance, ctx, tmpbuf, src, req, 0,
                            ND_RECORD_GET_STORE_LEN, d645);
    if (len < 0) {
        len = d645 ? nd_size(instance, tmpbuf, req)
                   : ctx->object_size(instance, tmpbuf, req);
    }
    return len;
}

//协议列选打包    rcsd_req:列选oad，   rcsd_src：原关联对象oad，
//mode：0，不拷贝数据，只计算长度   1，  解析数据，并返回长度
static int _record_data_package_01(void *instance, uint8_t *des, uint8_t *src,
                                   uint32_t *rcsd_req, uint32_t *rcsd_src,
                                   uint8_t mode, nd_dl698_record_ctx_t *ctx,
                                   const record_pkg_extra_t *ex)
{
    uint8_t *p_des = des, *p_src = src;
    uint8_t tmpbuf[200];
    uint8_t d645 = ex ? ex->dialect : 0;

    uint32_t req_count = rcsd_req[0];
    uint32_t src_count = rcsd_src[0];
    for (uint32_t i = 1; i <= req_count; i++) {
        p_src = src;
        uint32_t k;
        int single_len;
        for (k = 1; k <= src_count; k++) {
            if (check_capture_exist(rcsd_req[i], rcsd_src[k])) {
                single_len = record_value_len(instance, ctx, tmpbuf, p_src,
                                              rcsd_req[i], d645);
                if (single_len > 0) {
                    uint32_t n = 0;
                    while (n < (uint32_t)single_len && p_src[n] == 0xff) n++;
                    if (n >= (uint32_t)single_len) {
                        if (d645) {
                            uint16_t flen = ex->caplen ? ex->caplen[i] : 0;
                            p_des += record_package_fill(p_des, mode, 0xFF, flen);
                        } else {
                            p_des += record_package_fill(p_des, mode, ND_RECORD_TAG_NULL, 1);
                        }
                        p_src += single_len;
                    } else {
                        const uint8_t *srcbuf = tmpbuf;
                        int orig_len = record_change(instance, ctx, tmpbuf, p_src,
                                                     rcsd_req[i], rcsd_src[k],
                                                     ND_RECORD_READ, d645);
                        if (orig_len < 0) {
                            orig_len = single_len;
                            srcbuf = p_src;
                        }
                        if (mode) memcpy(p_des, srcbuf, (size_t)orig_len);
                        p_des += orig_len;
                        p_src += single_len;
                    }
                } else {
                    p_des += record_package_fill(p_des, mode, ND_RECORD_TAG_NULL, 1);
                    p_src++;
                }
                break;
            }
            int single_len2 = record_value_len(instance, ctx, tmpbuf, p_src,
                                               rcsd_src[k], d645);
            p_src += (single_len2 > 0) ? single_len2 : 1;
        }
        if (k > src_count) {
            if (d645) {
                int orig_len = record_change(instance, ctx, tmpbuf, p_src,
                                             rcsd_req[i], 0,
                                             ND_RECORD_GET_ORIGINAL_LEN, 1);
                if (orig_len < 0) orig_len = ex->caplen ? ex->caplen[i] : 0;
                p_des += record_package_fill(p_des, mode, 0xFF, (uint16_t)orig_len);
            } else {
                p_des += record_package_fill(p_des, mode, ND_RECORD_TAG_NULL, 1);
            }
        }
    }
    return (int)(p_des - des);
}

int nd_record_package_01_dialect(void *instance, uint8_t *des, uint8_t *src,
                                 uint32_t *req, uint32_t *rsrc,
                                 uint16_t *caplen, uint8_t mode, uint8_t dialect)
{
    record_pkg_extra_t ex = { dialect, caplen };
    return _record_data_package_01(instance, des, src, req, rsrc, mode, NULL, &ex);
}

//获取协议列选打包长度   rcsd_req:列选oad，   rcsd_src：原关联对象oad，   mode：0，不拷贝数据，只计算长度。  1，  解析数据，并返回长度
static int get_package_01_len(void *instance, uint8_t *des, uint8_t *src,
                              uint32_t *rcsd_req, uint32_t *rcsd_src,
                              nd_dl698_record_ctx_t *ctx,
                              const record_pkg_extra_t *ex)
{
    return _record_data_package_01(instance, des, src, rcsd_req, rcsd_src, 0, ctx, ex);
}

static int record_package_01(void *instance, uint8_t *des, uint8_t *src,
                             uint32_t *rcsd_req, uint32_t *rcsd_src,
                             nd_dl698_record_ctx_t *ctx,
                             const record_pkg_extra_t *ex)
{
    return _record_data_package_01(instance, des, src, rcsd_req, rcsd_src, 1, ctx, ex);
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
    //方案号
    if((oad&0xFFFF0000) == 0x50020000)
    {
        for(i = 1; i <= *(rcsd_req); i++ )
        {
            uint16_t oi = record_oad_oi(*(rcsd_req + i));
            if((0x2021 != oi)  && (0x2023 != oi))
            {
                break;
            }
        }

        if (i > *(rcsd_req))
        {
            i = 1;      //找不到取第一个
        }

        schemNo = record_oad_schem((*(rcsd_req + i)));

        if (schemNo > 7)
        {
            schemNo = 0;
        }

        //修改 请求的方案号
        for(i = 1; i <= *(rcsd_req); i++ )
        {
            uint16_t oi = record_oad_oi(*(rcsd_req + i));
            if((0x2021 == oi) || (0x2023 == oi))
            {
                *(rcsd_req + i) |=  (schemNo<<13);  // 分钟冻结 记录头 先加方案号
            }
        }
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
    uint32_t cur_data = record_u32_msb(p);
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
            value = record_u32_msb(p + 1);
        }
    }
    else if (req->mode == 0x01)
    {
        if (*src == ND_RECORD_TAG_DOUBLE_LONG_UNSIGNED)
        {
            value = record_u32_msb(src + 1);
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
    void *port = ctx->resource;
    void *instance = ctx->instance;
    void *platform = ctx->platform;
    uint8_t *buf = req->out;
    uint16_t buf_size = req->capacity;
    uint32_t record_save_index = 0;
    struct circular_info_t circular_info = {0};
    uint8_t *ptr_tmp = ctx->apdu_cache;
    uint32_t rcsd_src[ND_DL698_RECORD_MAX_RCSD];
    uint16_t i, read_num, number = 0;
    uint16_t judge_size, one_len = 0, len = 0;
    uint8_t count = 0, rcsd_schem = 0, non_period = 0, check_result = 0;
    uint32_t oad_schem = 0, value = 0;
    uint32_t interval = req->interval;
    uint32_t interval_special = req->interval_special;
    uint8_t d645 = ex ? ex->dialect : 0;
    uint8_t *p = d645 ? buf : buf + 3;
    uint8_t attr = record_oad_attribute(req->oad);
    uint16_t oi = record_oad_oi(req->oad);
    int ret;

    if (!d645) {
        ret = check_record_table_oad__support(instance, req->oad);
        if (ret < 0) return -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;
        if ((0x3005 == oi) && (attr != 7)) return record_response_null(buf);
        rcsd_schem = rcsd_req_schem_pro(req->oad, rcsd_req);
    }
    oad_schem = req->oad | (rcsd_schem << 13);
    ret = nd_record_storage_save_index(ctx->record_storage, oad_schem,
                                       &record_save_index);
    if (ret < 0) return -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;

    if (!d645 && (req->oad & 0xF0000000u) == 0x30000000u) {
        (void)stategrid_report_3320_list_confirmed(ctx->instance, ctx->channel,
                                                   req->oad, 0);
    }
    non_period = frz_non_period_type_judge((uint16_t)(req->oad >> 16));
    circular_info.start_mark = req->start_mark;
    circular_info.end_mark = req->end_mark;
    circular_info.mode = req->mode;

    switch (req->selector) {
    case 1:
    case 2:
        if ((1 == non_period) && ((req->mode == 2) || (req->mode == 3))) {
            interval = 0;
            circular_info.mode = 0;
        }
        (void)nd_log_output_port(port, record_save_index, ptr_tmp, 1, &circular_info);
        circular_info.mode = req->mode;
        if ((0 == non_period) && (req->selector == 1)
            && ((req->mode == 2) || (req->mode == 3))
            && circular_info.valid_num > 1) {
            circular_info.valid_num = 1;
        }
        break;
    case 9:
        (void)nd_log_output_port(port, record_save_index, ptr_tmp, 1, &circular_info);
        if (req->last_no == 0) {
            return d645 ? -ND_RECORD_645_EMPTY
                        : -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        }
        if (req->last_no > circular_info.valid_num) {
            return record_empty_result(buf, d645);
        }
        circular_info.curr_num = (uint16_t)(circular_info.valid_num - req->last_no);
        circular_info.valid_num = (uint16_t)(circular_info.curr_num + 1);
        break;
    default:
        break;
    }

    if ((circular_info.unit_size >
         (d645 ? (int)(cache_max - 500) : (int)ND_RECORD_MAX_UNIT_SIZE)) ||
        (circular_info.valid_num == 0)) {
        return record_empty_result(buf, d645);
    }

    get_capture_list(instance, oad_schem, rcsd_src, 3);
    check_result = 0;
    read_num = circular_info.valid_num;
    if (interval_special) interval = interval_special;
    for (i = circular_info.curr_num; i < read_num; i++) {
        nd_platform_watchdog_kick(platform);
        ret = nd_log_output_port(port, record_save_index, ptr_tmp,
                                 circular_info.unit_size, &circular_info);
        if (ret < 0) return -ND_DL698_RECORD_DAR_OTHERS_ERROR;
        if (one_len == 0)
            one_len = (uint16_t)get_package_01_len(instance, p + len, ptr_tmp,
                                                   rcsd_req, rcsd_src, ctx, ex);
        judge_size = (uint16_t)((p - buf) + (check_result == 1 ? one_len
                                                               : len + one_len));
        if (judge_size > buf_size) break;
        int emit = 0;
        if (interval > 0) {
            value = record_interval_basic_value(ptr_tmp, req, interval_special);
            if (number == 0) circular_info.start_mark = value;
            if (value == circular_info.start_mark) {
                circular_info.start_mark += interval;
                emit = 1;
            } else if (value > circular_info.start_mark) {
                uint32_t delta = value - circular_info.start_mark;
                if ((delta % interval) == 0) {
                    circular_info.start_mark = value + interval;
                    emit = 1;
                } else {
                    circular_info.start_mark += ((delta / interval) + 1) * interval;
                }
            }
        } else {
            check_result = record_select_time_check(ptr_tmp, non_period, req);
            if (check_result > 0) {
                if ((check_result == 1) && (number >= 1)) {
                    len = (uint16_t)(len - one_len);
                    number = 0;
                }
                emit = 1;
            }
        }
        if (emit) {
            one_len = (uint16_t)record_package_01(instance, p + len, ptr_tmp,
                                                  rcsd_req, rcsd_src, ctx, ex);
            len = (uint16_t)(len + one_len);
            number++;
        }
    }

    if (d645) return (int)len;
    count = record_len_encode(buf, number);
    if (count < 3) record_move(buf + count, p, len);
    len = (uint16_t)(len + count);
    return (int)len;
}

int nd_record_645_package(void *instance, uint8_t *scratch, uint32_t oad,
                          uint16_t last_no, const uint32_t *columns,
                          uint8_t rcsd_n, const uint16_t *caplen, uint8_t *out)
{
    nd_dl698_record_ctx_t ctx;
    nd_dl698_record_req_t req;
    uint32_t rcsd_req[51];
    record_pkg_extra_t ex = { 1, caplen };

    if (rcsd_n > 50) return -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
    memset(&ctx, 0, sizeof(ctx));
    ctx.instance = instance;
    ctx.record_storage = instance;
    ctx.resource = instance;
    ctx.platform = instance;
    ctx.apdu_cache = scratch;
    memset(&req, 0, sizeof(req));
    req.oad = oad;
    req.selector = 9;
    req.mode = 0;
    req.last_no = last_no;
    req.end_mark = 0xFFFFFFFFu;
    req.rcsd = columns;
    req.rcsd_n = rcsd_n;
    req.out = out;
    req.capacity = 0xFFFFu;
    rcsd_req[0] = rcsd_n;
    if (rcsd_n > 0) {
        memcpy(&rcsd_req[1], columns, (size_t)rcsd_n * sizeof(rcsd_req[0]));
    }
    return record_data_package(&ctx, &req, rcsd_req, &ex);
}

static int record_port_read(void * ctx, const nd_dl698_record_req_t *req,
                            nd_dl698_record_rsp_t *rsp)
{
    nd_dl698_record_ctx_t *binding = (nd_dl698_record_ctx_t *)ctx;
    uint32_t rcsd_req[ND_DL698_RECORD_MAX_RCSD + 1];
    int ret;

    rsp->length = 0;
    rsp->dar = 0;

    if ((req->rcsd_n > ND_DL698_RECORD_MAX_RCSD)
        || ((req->rcsd_n > 0) && (req->rcsd == NULL)))
    {
        rsp->dar = ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        return -1;
    }

    if (req->rcsd_n == 0)
    {
        /* Legacy default capture list: RCSD count 0 expands to the stored
         * capture list for every record OAD except 0x50020200, which the
         * protocol rejects before reaching the port. The legacy decoder
         * ignored the helper result and kept the record-head entries it had
         * already filled, so a failed capture read is not fatal. */
        rcsd_req[0] = 0;
        (void)get_capture_list(binding->instance, req->oad, rcsd_req, 3);
        if (rcsd_req[0] > ND_DL698_RECORD_MAX_RCSD)
        {
            rsp->dar = ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
            return -1;
        }
    }
    else
    {
        rcsd_req[0] = req->rcsd_n;
        memcpy(&rcsd_req[1], req->rcsd,
               (size_t)req->rcsd_n * sizeof(rcsd_req[0]));
    }

    ret = record_data_package(binding, req, rcsd_req, NULL);
    if (ret < 0)
    {
        rsp->dar = (int16_t)-ret;
        return -1;
    }
    rsp->length = (uint16_t)ret;
    return 0;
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
