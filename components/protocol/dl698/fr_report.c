#include <stdbool.h>
#include <stddef.h>

#include "components/core/fifo/fifo.h"
#include "components/core/ports/meter_base.h"
#include "components/core/ports/pipeline_view.h"
#include "components/core/types/utils.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "domain/common/status.h"
#include "fr_645_report.h"
#include "fr_698.h"
#include "fr_698_internal.h"
#include "fr_report_frames.h"
#include "parameter_port.h"
#include "report_list.h"

/* The 698 adapter keeps the report wire duties: the REPORT-Response ACK
 * decode, the follow-report optional composition and the 3320 list parameter
 * codec. Scheduling, retry, policy and list state are in the product report
 * port; the functions the product calls here are thin dispatchers over it. */

/* Shared 698 APDU cache layout for one report build: the final APDU copies
 * over 0..; the record package / encoded 3320 items use 500..; decoded OADs
 * use 800..; the raw parameter list uses 1040... */
#define ND_REPORT_SCRATCH_ITEMS 800u
#define ND_REPORT_SCRATCH_LIST 1040u

static const dl698_parameter_t report_3320_keys[4] = {
    DL698_PARAM_REPORT_3320_LIST_IR,
    DL698_PARAM_REPORT_3320_LIST_RS485_1,
    DL698_PARAM_REPORT_3320_LIST_PLC,
    DL698_PARAM_REPORT_3320_LIST_RS485_2,
};

static int report_list_io(void *instance, uint16_t channel, uint8_t *buffer,
                          uint16_t length, struct context_698_t *ctx, int write)
{
    (void)instance;
    if (channel >= 4u) {
        return -1;
    }
    return write
               ? dl698_parameter_write(ctx->parameter,
                                       report_3320_keys[channel], buffer,
                                       length)
               : dl698_parameter_read(ctx->parameter,
                                      report_3320_keys[channel], buffer,
                                      length);
}

int dl698_report_list_read(void * instance, uint16_t channel, uint8_t* buffer, uint16_t length, struct context_698_t *ctx)
{
    return report_list_io(instance, channel, buffer, length, ctx, 0);
}

int dl698_report_list_write(void * instance, uint16_t channel, const uint8_t* buffer, uint16_t length, struct context_698_t *ctx)
{
    return report_list_io(instance, channel, (uint8_t *)buffer, length, ctx, 1);
}

static const nd_dl698_report_port_t *report_port_of(struct context_698_t *ctx)
{
    return ctx != NULL ? ctx->report_port : NULL;
}

void report_2015state_judge(void *instance, struct context_698_t *ctx)
{
    const nd_dl698_report_port_t *port = report_port_of(ctx);

    if ((port == NULL) || (port->poll == NULL)) {
        return;
    }
    (void)port->poll(ctx->report_ctx);
    EventOut_698_check(instance, ctx);
}

//跟随上报相关
int fr_follow_report_optional(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache;
    uint8_t* dst;
    uint8_t* p;
    uint8_t* p_tmp;
    uint32_t oad = 0, mask = 0;
    uint16_t len = 0;
    uint8_t num = 0, flag = 0;
    nd_dl698_report_list_t list;
    uint8_t list_buf[241];
    nd_dl698_report_value_t value = { 0 };
    const nd_dl698_report_port_t *port;

    if((ctx == NULL) || !nd_mb_get_valid(instance))
    {
        return 0;
    }

    port = report_port_of(ctx);
    if (port == NULL) {
        return 0;
    }

    if (!port->follow(ctx->report_ctx, ND_DL698_REPORT_CHANNEL_ENABLED,
                      ctx->channel, NULL, NULL)
        || !port->follow(ctx->report_ctx, ND_DL698_REPORT_FOLLOW_ENABLED,
                         0, NULL, NULL))
    {
        return 0;
    }

    if ((dl698_report_list_read(instance, ctx->channel, list_buf,
                                sizeof(list_buf), ctx) == 0)
        && (nd_report_list_parse(&list, list_buf, sizeof(list_buf)) == 0)
        && port->follow(ctx->report_ctx, ND_DL698_REPORT_LATEST_OAD,
                        0, &list, &value)) {
        oad = value.oad;
    }
    if (oad != 0)
    {
        num++;
        flag |= 0x01;
    }

    (void)port->follow(ctx->report_ctx, ND_DL698_REPORT_MASK_2015,
                       ctx->channel, NULL, &value);
    mask = value.mask;
    if (mask != 0)
    {
        num++;
        flag |= 0x02;
    }

    if (num == 0)
    {
        return 0;
    }

    cache = ctx->apdu;
    dst = cache->buf_ptr + cache->wr;
    p = ctx->apdu_cache; //临时缓冲区
    p_tmp = ctx->apdu_cache;

    *p++ = 1;
    *p++ = 1;
    *p++ = num;

    if (flag & 0x01)
    {
        *p++ = 0x33;
        *p++ = 0x20;
        *p++ = 0x02;
        *p++ = 0x01;
        *p++ = 1;
        *p++ = TYPE_OAD;
        p += uint32_to_buf_msb(oad, p);
    }

    if (flag & 0x02)
    {
        *p++ = 0x20;
        *p++ = 0x15;
        *p++ = 0x02;
        *p++ = 0x00;
        *p++ = 1;
        *p++ = TYPE_bit_string;
        *p++ = 0x20;
        p += uint32_to_buf_msb(mask, p);
    }

    len = (p - p_tmp);

    if (apdu_cache_getFree(cache) < len)
    {
        return 0;
    }

    ndv_memcopy(dst, p_tmp, len);

    cache->wr += len;

    return (uint16_t)len;
}

//模块上报引脚 EventOut处理
void EventOut_698_check(void *instance, struct context_698_t *ctx)
{
    const nd_dl698_report_port_t *port = report_port_of(ctx);
    nd_dl698_report_list_t list;
    uint8_t list_buf[241];
    const nd_dl698_report_list_t *list_ptr = NULL;

    if ((port == NULL) || (port->state == NULL)) {
        return;
    }

    if ((dl698_report_list_read(instance, FR_698_CHL_PLC, list_buf,
                                sizeof(list_buf), ctx) == 0)
        && (nd_report_list_parse(&list, list_buf, sizeof(list_buf)) == 0)) {
        list_ptr = &list;
    }
    (void)port->state(ctx->report_ctx, ND_DL698_REPORT_STATE_EVENT_OUT, 0,
                      list_ptr);
}

//清除3320和2015事件清零时调用
void report_3320list_2015state_clear(void * instance, struct context_698_t *ctx)
{
    uint8_t i, buf[1] = {0};

    if (ctx == NULL) {
        return;
    }

    for (i = 0; i< 4; i++)
    {
        nd_mb_set_report_2015_state(instance, i, 0);
        (void)dl698_report_list_write(instance, (uint16_t)i, buf, 1, ctx);
    }
    //跟随上报状态字 存e2p
    nd_mb_do_save_report_2015_state(instance);

    nd_mb_set_report_2015_cache(instance, 0);

    EventOut_698_check(instance, ctx);
}


//上报应答
int fr_handle_report_response(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
uint8_t need_report_piid = false;
    uint8_t num,flag;
    uint32_t oad, State2015_reset = 0xFFFFFFFF;
    uint8_t *p;
    uint8_t *apdu_rx;

    if (ctx == NULL) {
        return 0;
    }
    apdu_rx = (ctx->apdu_d_rx + ctx->apdu_rx_offset);

    if (1 == get_addr_type(ctx->SA))
    {
        return 0;
    }

    if(ctx->channel != FR_698_CHL_PLC)//RS485是1061，模块是1062
    {
         return 0;
    }

    p = apdu_rx ;
    num = *p++;
    ctx->apdu_rx_offset += 7;

    for(flag = 0; flag < num; flag++)
    {
        oad = buf_to_uint32_msb(p);
        p += 4;
        ctx->apdu_rx_offset += 4;
        if((oad == 0x33200201) || (oad == 0x33200200))
        {
            if(active_report_3320list_confirmed(instance, ctx))
            {
                nd_mb_set_active_report_cmdtype(instance, nd_mb_get_active_report_cmdtype(instance) & ~ACTIVE_REPORT_3320);
                nd_mb_set_active_report_retry_cnt(instance, R_3320, 0);
                need_report_piid = true;
            }
        }
        else if(oad == 0x30110201)
        {

            if(report_3320list_confirmed(instance, FR_698_CHL_PLC, oad&0xFFFFFF00, 0, ctx))
            {
                need_report_piid = true;
            }
        }
        else if(oad == 0x20150200)
        {
            if(nd_mb_get_report_2015_state(instance, FR_698_CHL_PLC) == 0)//确认2015时没有要确认的数据，则不做后续处理
            {
                return 0;
            }
            nd_mb_set_report_2015_state(instance, FR_698_CHL_PLC, 0);
            nd_mb_set_active_report_cmdtype(instance, nd_mb_get_active_report_cmdtype(instance) & ~ACTIVE_REPORT_2015);
            nd_mb_set_active_report_retry_cnt(instance, R_2015, 0);
            need_report_piid = true;

            State2015_reset = 0xFFFFFFFF;
            report_stat_reset_from_698(instance,  State2015_reset);
        }
    }
    if(need_report_piid)
        nd_mb_set_report_piid(instance, nd_mb_get_report_piid(instance) + 1);

    EventOut_698_check(instance, ctx);
    return 0;
}


//add_or_del: 0 删除  1新增,          0xFF: 传入属性6，自动删除属性6/7/8/9 [针对分项事件清零]
static uint8_t report_3320list_update(void * instance, uint8_t chn, uint8_t add_or_del, uint32_t oad, struct context_698_t *ctx)
{
    nd_report_list_t list;
    uint8_t buf[241];
    uint8_t changed;
    const nd_dl698_report_port_t *port = report_port_of(ctx);

    if (port == NULL) {
        return false;
    }
    if (dl698_report_list_read(instance, (uint16_t)chn, buf, sizeof(buf), ctx) != 0)
    {
        return false;
    }
    if (nd_report_list_parse(&list, buf, sizeof(buf)) != 0)
    {
        return false;
    }

    if (add_or_del == 1)
    {
        changed = (uint8_t)port->list(ctx->report_ctx,
                                      ND_DL698_REPORT_LIST_ADD, chn, oad, 0,
                                      &list);
    }
    else
    {
        changed = (uint8_t)port->list(ctx->report_ctx,
                                      ND_DL698_REPORT_LIST_REMOVE, 0, oad,
                                      add_or_del == 0xFF ? 4u : 1u, &list);
    }

    if (!changed)
    {
        return true;
    }
    if (nd_report_list_encode(&list, buf, sizeof(buf)) == 0)
    {
        return false;
    }
    return dl698_report_list_write(instance, (uint16_t)chn, buf, sizeof(buf), ctx) == 0;
}


//3320上报列表新增         oad 带属性特征
//事件记录处调用
void report_3320list_add(void * instance,uint32_t oad, struct context_698_t *ctx)
{
    uint8_t i;
    uint8_t comm_chn[4] = { FR_698_CHL_IR, FR_698_CHL_RS485_1,  FR_698_CHL_PLC,  FR_698_CHL_RS485_2 };
    const nd_dl698_report_port_t *port = report_port_of(ctx);

    if (port == NULL) {
        return;
    }

    for (i = 0; i< (sizeof(comm_chn) / sizeof(comm_chn[0])); i++)
    {
        report_3320list_update(instance, comm_chn[i], 1, oad, ctx);
    }

    EventOut_698_check(instance, ctx);

}

uint8_t active_report_3320list_confirmed(void * instance, struct context_698_t *ctx)
{
    nd_report_list_t list;
    uint8_t *tmpbuf;
    const nd_dl698_report_port_t *port = report_port_of(ctx);

    if (port == NULL) {
        return false;
    }
    tmpbuf = ctx->apdu_cache;

    if (dl698_report_list_read(instance, FR_698_CHL_PLC, tmpbuf, 241, ctx) != 0)
    {
        return false;
    }
    if (nd_report_list_parse(&list, tmpbuf, 241) != 0)
    {
        return false;
    }

    if (!port->list(ctx->report_ctx, ND_DL698_REPORT_LIST_ACTIVE_CONFIRM,
                    0, 0, 0, &list))
    {
        return false;
    }
    if (nd_report_list_encode(&list, tmpbuf, 241) == 0)
    {
        return false;
    }
    return dl698_report_list_write(instance, FR_698_CHL_PLC, tmpbuf, 241, ctx) == 0;
}


//上报列表确认
//confirm_SUB_event:0,  只确认单个oad               0xFF:确认分项事件所有6/7/8/9属性
uint8_t report_3320list_confirmed(void * instance, uint8_t chn, uint32_t oad, uint8_t confirm_SUB_event, struct context_698_t *ctx)
{
    const nd_dl698_report_port_t *port = report_port_of(ctx);

    if (port == NULL) {
        return false;
    }

    //新增事件列表
    if(confirm_SUB_event != 0xFF) // 非 ff 即0
    {
        confirm_SUB_event = 0;
    }

    if (false == report_3320list_update(instance, chn, confirm_SUB_event, oad, ctx))
    {
        return false;
    }

    (void)port->list(ctx->report_ctx, ND_DL698_REPORT_LIST_CONFIRM_DONE,
                     chn, oad, 0, NULL);

    EventOut_698_check(instance, ctx);

    return true;
}

uint8_t report_3320list_confirmed_All_channel(void * instance, uint32_t oad, struct context_698_t *ctx)
{
uint8_t i;
    uint8_t comm_chn[4] = { FR_698_CHL_IR, FR_698_CHL_RS485_1,  FR_698_CHL_PLC,  FR_698_CHL_RS485_2 };
    nd_dl698_report_value_t value = { 0 };
    const nd_dl698_report_port_t *port = report_port_of(ctx);

    if (port == NULL) {
        return false;
    }
    value.oad = oad;
    if (!port->follow(ctx->report_ctx, ND_DL698_REPORT_CONFIRM_VARIANT,
                      0, NULL, &value)) {
        return false;
    }

    for (i = 0; i< (sizeof(comm_chn) / sizeof(comm_chn[0])); i++)
    {
        report_3320list_confirmed(instance, comm_chn[i], value.oad, value.sub,
                                  ctx);
    }

    return true;
}



//2015上报状态字更新                调用地方
uint8_t report_2015state_update(void * instance, uint32_t mask, struct context_698_t *ctx)
{
    const nd_dl698_report_port_t *port = report_port_of(ctx);

    if (port == NULL) {
        return false;
    }

    (void)port->state(ctx->report_ctx, ND_DL698_REPORT_STATE_UPDATE_2015,
                      mask, NULL);

    EventOut_698_check(instance, ctx);

    return true;
}

// 掉电事件 发生和恢复 主动上报组帧(apdu)
uint8_t nd_fr698_report_pending(void *instance, struct context_698_t *ctx)
{
    (void)instance;
    uint16_t *flag = ctx->report_flag;

    return flag != NULL && *flag == 0xa55a;
}

void nd_fr698_report_clear(void *instance, struct context_698_t *ctx)
{
    (void)instance;
    uint16_t *flag = ctx->report_flag;

    if (flag != NULL) {
        *flag = 0;
    }
}

static int report_build_job(void *instance, struct context_698_t *ctx,
                            const nd_dl698_report_job_t *job,
                            const nd_dl698_report_query_t *query)
{
    nd_dl698_report_source_t src;
    nd_dl698_report_list_t list;
    uint8_t *list_buf;
    const nd_dl698_report_list_t *list_ptr = NULL;
    uint32_t *scratch;
    int len;

    if ((ctx->report_port == NULL) || (ctx->apdu_cache == NULL)) {
        return 0;
    }
    list_buf = ctx->apdu_cache + ND_REPORT_SCRATCH_LIST;
    if ((dl698_report_list_read(instance, FR_698_CHL_PLC, list_buf, 241,
                                ctx) == 0)
        && (nd_report_list_parse(&list, list_buf, 241) == 0)) {
        list_ptr = &list;
    }

    scratch = (uint32_t *)(void *)(ctx->apdu_cache + ND_REPORT_SCRATCH_ITEMS);
    src = (nd_dl698_report_source_t){
        .items = scratch,
        .rcsd = scratch,
        .items_capacity = (uint8_t)ND_DL698_REPORT_LIST_MAX,
        .rcsd_capacity = (uint8_t)(ND_DL698_REPORT_MAX_RCSD + 1u),
    };

    if (ctx->report_port->source(ctx->report_ctx, job, query, list_ptr,
                                 &src) <= 0) {
        (void)ctx->report_port->commit(ctx->report_ctx, job, query, 0);
        return 0;
    }

    if (job->kind == ND_DL698_REPORT_NORMAL) {
        len = nd_report_build_normal(instance, ctx, &src);
    } else {
        len = nd_report_build_3011(instance, ctx,
                                   job->kind == ND_DL698_REPORT_3011_END,
                                   &src);
    }
    (void)ctx->report_port->commit(ctx->report_ctx, job, query, len > 0);
    return len;
}

/* One active-report pass: ask the product for the next job, lay out its frame,
 * and persist the retry outcome. A failed 3011 frame probes for a pending
 * normal report on a powered meter, as the legacy scheduler did. */
static int report_build(void *instance, struct context_698_t *ctx,
                        uint8_t get_data)
{
    nd_dl698_report_query_t query;
    nd_dl698_report_job_t job;
    int len;

    if ((ctx == NULL) || (ctx->report_port == NULL)) {
        return 0;
    }

    query.get_data = get_data;
    query.skip_3011_start = 0;
    if (ctx->report_port->next(ctx->report_ctx, &query, &job) <= 0) {
        return 0;
    }

    len = report_build_job(instance, ctx, &job, &query);
    if ((len <= 0) && (nd_mb_get_power_state(instance) == ND_POWER_ON)
        && (job.kind != ND_DL698_REPORT_NORMAL)) {
        query.skip_3011_start = 1;
        if ((ctx->report_port->next(ctx->report_ctx, &query, &job) > 0)
            && (job.kind == ND_DL698_REPORT_NORMAL)) {
            len = report_build_job(instance, ctx, &job, &query);
        } else {
            len = 0;
        }
    }
    return len;
}

int active_report_handle(void * instance, struct context_698_t *ctx)
{
    nd_dl698_msg_t mesg = { 0 };
    uint8_t buf[4];
    int len;

    if (ctx == NULL) {
        return 0;
    }
    len = report_build(instance, ctx, 0);//只判断是否有主动上报

    if (len > 0) {
        buf[0] = 0x88;
        buf[1] = 0x01;
        buf[2] = (uint8_t)(len >> 8);
        buf[3] = (uint8_t)len;
        mesg.len = 4;
        mesg.payload = buf;
        mesg.to = FR_698_PID_PLC_TX;
        mesg.from = FR_698_PID_PLC_TX;

        if ((ctx != NULL) && (ctx->send != NULL)) {
            ctx->send(instance, NULL, &mesg);
        }
    }
    return 0;
}


int get_report_apdu(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t *ctx = (struct context_698_t *)nd_pipeline_ctx(pipeline);

    (void)mesg;
    if (ctx == NULL) {
        return 0;
    }
    return report_build(instance, ctx, 1);
}
