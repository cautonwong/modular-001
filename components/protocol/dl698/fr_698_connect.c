#include <stdbool.h>
#include "components/core/fifo/fifo.h"
#include "components/core/ports/record_storage.h"
#include "fr_698.h"
#include "fr_698_internal.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "parameter_port.h"
#include "components/core/ports/meter_base.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"
#include <string.h>


enum connect_result_e
{
    CONNECT_RESULT_SUCCESS               = 0,    /**< 允许建立应用连接 */
    CONNECT_RESULT_PASSWORD_ERR          = 1,    /**< 密码错误 */
    CONNECT_RESULT_SYMMETRIC_DECODE_ERR  = 2,    /**< 对称解密错误 */
    CONNECT_RESULT_ASYMMETRIC_DECODE_ERR = 3,    /**< 非对称解密错误 */
    CONNECT_RESULT_SIGNATURE_ERR         = 4,    /**< 签名错误 */
    CONNECT_RESULT_VERSION_NOT_MATCH     = 5,    /**< 协议版本不匹配 */
    CONNECT_RESULT_ESM_ERR               = 6,    /**< ESAM */
    CONNECT_RESULT_OTHERS_ERR            = 255,  /**< 其他错误 */
};

enum connect_mode_e
{
    NullSecurity = 0,
    PasswordSecurity,
    SymmetrySecurity,
    SignatureSecurity,
    Security_MAX
};

//通道顺序 :红外、485-1，载波，485-2；
const struct connect_request_t default_connect =
{
    0x0016,
    {0xFF,0xFF,0xFF,0xff,0xc0,0x00,0x00,0x00},
    {0xFF,0xFE,0xC4,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    0x0200,
    0x0200,
    0x01,
    0x07d0,
    0x00001C20,
    0x02,
};

struct connect_request_t get_default_connect_para(uint8_t channel)
{
    struct connect_request_t default_connect_para;
    ndv_memcopy((uint8_t *)&default_connect_para,  (uint8_t *)&default_connect, sizeof(struct connect_request_t));
    if(channel == FR_698_CHL_IR)
    {
        default_connect_para.send_frm_size = 200;
        default_connect_para.recv_frm_size = 200;
    }
    else if(channel == FR_698_CHL_PLC)
    {
        default_connect_para.send_frm_size = 255; //
        default_connect_para.recv_frm_size = 255;
    }
    return default_connect_para;
}

/* CONNECT-Response body: PIID, vendor block and the negotiated parameters.
 * Returns the connect-timeout slot so a session limit can rewrite it. */
static uint8_t *connect_response_head(struct context_698_t *ctx)
{
    struct connect_request_t *cfg = ctx->cfg_connect;
    struct fifo_t *cache = ctx->apdu;
    uint8_t *p = cache->buf_ptr;
    uint8_t *timeout;

    cache->wr = cache->wr - 3;
    *(p + cache->wr) |= 0x82;  //应答
    cache->wr++;
    *(p + cache->wr) = ctx->PIID;
    cache->wr++;
    memset((p + cache->wr), 0x30, 32);//厂家信息
    cache->wr = cache->wr + 32;

    mem_swap_cpy((p + cache->wr), (uint8_t*)&cfg->pro_ver, 2);//版本号
    cache->wr = cache->wr + 2;
    ndv_memcopy((p + cache->wr), (uint8_t*)&cfg->protocal_conformance, 8);
    cache->wr = cache->wr + 8;
    ndv_memcopy((p + cache->wr), (uint8_t*)&cfg->function_conformance, 16);
    cache->wr = cache->wr + 16;
    mem_swap_cpy((p + cache->wr), (uint8_t*)&cfg->send_frm_size, 2);
    cache->wr = cache->wr + 2;
    mem_swap_cpy((p + cache->wr), (uint8_t*)&cfg->recv_frm_size, 2);
    cache->wr = cache->wr + 2;
    *(p + cache->wr) = cfg->client_win_size;
    cache->wr = cache->wr + 1;
    mem_swap_cpy((p + cache->wr), (uint8_t*)&cfg->client_apdu_size, 2);
    cache->wr = cache->wr + 2;

    timeout = p + cache->wr;
    mem_swap_cpy(timeout, (uint8_t*)&cfg->connect_time, 4);
    cache->wr = cache->wr + 4;
    return timeout;
}

static void connect_result_tail(struct context_698_t *ctx, uint8_t result,
                                uint8_t attach)
{
    struct fifo_t *cache = ctx->apdu;
    cache->buf_ptr[cache->wr++] = result;
    cache->buf_ptr[cache->wr++] = attach;
}

/* ESAM session limit and the shared CONNECT bookkeeping. */
static void connect_session_start(void * instance, void * pipeline,
                                  struct context_698_t *ctx, uint8_t channel,
                                  uint8_t cilent_index, uint8_t *info,
                                  uint8_t *timeout_slot,
                                  uint8_t invalidate_term_auth)
{
    uint32_t esam_session_timeout;

    read_esam_info(instance, info, cilent_index ? 20 : 5);
    esam_session_timeout = buf_to_uint32_msb(&info[0]);
    esam_session_timeout = 60 * esam_session_timeout;

    if (esam_session_timeout == 0)
    {
        esam_session_timeout = (uint32_t)nd_mb_get_connect_timeout(
            instance, channel, cilent_index);
    }

    if ((uint32_t)nd_mb_get_connect_timeout(instance, channel,
                                            cilent_index)
        > esam_session_timeout)
    {
        nd_mb_set_connect_timeout(instance, channel, cilent_index,
                                  (int32_t)esam_session_timeout);
        mem_swap_cpy(timeout_slot, (uint8_t*)&esam_session_timeout, 4);
    }

    nd_mb_set_esam_connect_timeout(instance, channel, cilent_index,
                                   (int32_t)esam_session_timeout);
    nd_mb_set_current_connect_channel(instance, cilent_index, channel);
    nd_mb_set_connect_status(instance, channel, cilent_index, true);
    nd_mb_set_connect_timeout_cnt(instance, channel, cilent_index, 0);

    if (invalidate_term_auth)
    {
        nd_mb_set_term_auth_timeout(instance, 0);
    }

    ND_RECORD_STORAGE_DISCARD(nd_record_storage_clear_program_list(ctx->record_storage, pipeline, NULL));
}

static int __common_process(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    (void)instance;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);

    ctx->apdu_rx_offset += 38;
    (void)connect_response_head(ctx);
    connect_result_tail(ctx, DL698_SEC_OTHERS_ERR, 0);
    return DL698_SEC_OTHERS_ERR;
}

/* PasswordSecurity ::= visible-string. The mechanism payload follows the
 * 38-byte CONNECT body. Parse it from the received APDU with bounds. */
static int connect_password_extract(const uint8_t *p, uint16_t remaining,
                                    uint8_t *out, uint16_t out_size)
{
    uint16_t total;
    uint16_t payload = 0;
    uint16_t form;

    if (remaining < 2 || p[0] != TYPE_visible_string) {
        return -1;
    }
    total = axdr_get_len(p, remaining);
    if (total == 0 || total > remaining) {
        return -1;
    }
    form = axdr_decode(TYPE_visible_string, p + 1, &payload);
    if (form == 0 || (uint32_t)1 + form + payload > remaining) {
        return -1;
    }
    if (payload > out_size) {
        return -1;
    }
    memcpy(out, p + 1 + form, payload);
    return (int)payload;
}

static int __password_process(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;

    uint8_t buf[70];
    uint8_t received[33] = {0};
    uint8_t stored[8] = {0};
    int received_len;
    int ret = DL698_SEC_SUCCESS;
    uint8_t cilent_index = CA_TYPE_TER(ctx->CA) ? 1 : 0;
    uint8_t channel = (ctx->channel < FR_698_CHL_NUM) ? ctx->channel : 0;
    uint8_t *timeout;

    received_len = connect_password_extract(apdu_rx + ctx->apdu_rx_offset,
                                            fr_698_rx_remaining(ctx),
                                            received, sizeof(received));
    if ((received_len != (int)sizeof(stored))
        || (dl698_parameter_read(ctx->parameter,
                                 DL698_PARAM_CONNECT_PASSWORD, stored,
                                 sizeof(stored)) != 0)
        || (0 != mem_compare(received, stored, sizeof(stored))))
    {
        ret = DL698_SEC_PASSWORD_ERR;
    }

    memcpy(buf, apdu_rx + ctx->apdu_rx_offset, 38);
    ctx->apdu_rx_offset += 38;

    timeout = connect_response_head(ctx);
    if (ret == DL698_SEC_SUCCESS)
    {
        connect_result_tail(ctx, 0, 0);
        connect_session_start(instance, pipeline, ctx, channel, cilent_index,
                              buf, timeout, 0);
        return DL698_SEC_SUCCESS;
    }

    connect_result_tail(ctx, DL698_SEC_PASSWORD_ERR, 0);
    return DL698_SEC_OTHERS_ERR;
}

static int __symmetry_process(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;

    uint8_t buf[70];
    uint8_t rn_len = 0;
    uint8_t cilent_index = CA_TYPE_TER(ctx->CA) ? 1 : 0;
    uint8_t channel = (ctx->channel < FR_698_CHL_NUM) ? ctx->channel : 0;
    uint8_t *timeout;
    int len_len = 0;

    memcpy(buf, apdu_rx + ctx->apdu_rx_offset, 38);
    ctx->apdu_rx_offset += 38;

    timeout = connect_response_head(ctx);
    nd_mb_set_connect_timeout(instance, channel, cilent_index,
                              ctx->cfg_connect->connect_time);

    len_len = esam_consult_key(instance, CA_TYPE_TER(ctx->CA), buf + 1);

    if(len_len > 0)
    {
        connect_result_tail(ctx, 0, 1);

        rn_len = cilent_index ? 64 : 48;
        *(ctx->apdu->buf_ptr + ctx->apdu->wr) = rn_len;
        ctx->apdu->wr++;
        memcpy((ctx->apdu->buf_ptr + ctx->apdu->wr), buf + 1, rn_len);
        ctx->apdu->wr = ctx->apdu->wr + rn_len;
        *(ctx->apdu->buf_ptr + ctx->apdu->wr) = 4;
        ctx->apdu->wr++;
        memcpy((ctx->apdu->buf_ptr + ctx->apdu->wr), buf + 1 + rn_len, 4);
        ctx->apdu->wr = ctx->apdu->wr + 4;

        connect_session_start(instance, pipeline, ctx, channel, cilent_index,
                              buf, timeout, (uint8_t)(cilent_index == 1));
        return DAR_SUCCESS;
    }

    connect_result_tail(ctx, DL698_SEC_SYMMETRIC_DECODE_ERR, 0);
    nd_mb_set_connect_status(instance, channel, cilent_index, false);
    nd_mb_set_connect_timeout(instance, channel, cilent_index, 0);
    return DAR_ESAM_CHECK_FAILED;
}

static int __signature_process(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    (void)instance;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);

    ctx->apdu_rx_offset += 38;
    (void)connect_response_head(ctx);
    connect_result_tail(ctx, DL698_SEC_SIGNATURE_ERR, 0);
    return DL698_SEC_SIGNATURE_ERR;
}

static uint32_t __get_connect_info(uint32_t val, uint32_t def_val)
{
    if ((val == 0) || (val > def_val)){
        return def_val;
    }
    return val;
}

static void __consistency_block(uint8_t *data,  uint8_t* cfg_data, const uint8_t* default_data,uint8_t len)
{
    for (uint8_t i = 0; i < len; i++){
        data[i] = cfg_data[i] & default_data[i];
    }
}

static void ___get_consult_info(struct connect_request_t *connect, struct connect_request_t *connect_cache, const struct connect_request_t *factory_connect)
{
    __consistency_block(connect->protocal_conformance, connect_cache->protocal_conformance, factory_connect->protocal_conformance, 8);
    __consistency_block(connect->function_conformance, connect_cache->function_conformance, factory_connect->function_conformance, 16);

    connect->send_frm_size      = __get_connect_info(connect_cache->recv_frm_size, factory_connect->send_frm_size);
    connect->recv_frm_size      = __get_connect_info(connect_cache->send_frm_size, factory_connect->recv_frm_size);
    connect->client_win_size    = __get_connect_info(connect_cache->client_win_size, factory_connect->client_win_size);
    connect->client_apdu_size   = __get_connect_info(connect_cache->client_apdu_size, factory_connect->client_apdu_size);
    connect->connect_time       = __get_connect_info(connect_cache->connect_time, factory_connect->connect_time);
}


int fr_handle_disconnect(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t cilent_index = CA_TYPE_TER(ctx->CA) ? 1 : 0;
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;
    uint16_t offset= 0;

    nd_mb_set_connect_timeout(instance, ctx->channel, cilent_index, 0);
    nd_mb_set_esam_connect_timeout(instance, ctx->channel, cilent_index, 0);
    nd_mb_set_connect_status(instance, ctx->channel, cilent_index, false);

    if ((nd_mb_get_connect_status(instance, ctx->channel, 0) == false)&& (nd_mb_get_connect_status(instance, ctx->channel, 1) == false))
    {
        ND_RECORD_STORAGE_DISCARD(nd_record_storage_clear_program_list(ctx->record_storage, pipeline, NULL));
    }

    offset = cache->wr;
    p[offset-2] = p[offset-1];
    p[offset-1] = 0;
    return 1;
}

static int __connect_reject(void * pipeline)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);

    (void)connect_response_head(ctx);
    connect_result_tail(ctx, DL698_SEC_OTHERS_ERR, 0);
    return DL698_SEC_OTHERS_ERR;
}

int fr_handle_connect(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct connect_request_t *cfg = ctx->cfg_connect;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    struct connect_request_t connect = {0};
    struct connect_request_t default_connect_para = {0};
    struct connect_request_t cfg_connect_cache = {0};
    int result = DAR_OTHERS_ERROR;
    int reject = 0;
    uint16_t offset = 0;
    uint8_t channel = (ctx->channel < FR_698_CHL_NUM) ? ctx->channel : 0;
    uint8_t *body = apdu_rx + ctx->apdu_rx_offset;

    // 通配地址 拒绝服务；fr_apdu_effective_check 会清掉类型位，用解析时快照
    if(SA_TYPE_GENERAL == ctx->sa_type_raw) {
        reject = 1;
    }

    mem_swap_cpy((uint8_t*)&connect.pro_ver, body + offset, 2);//版本号
    offset += 2;
    ndv_memcopy((uint8_t*)&connect.protocal_conformance, body + offset, 8);//期望协议一致性块
    offset += 8;
    ndv_memcopy((uint8_t*)&connect.function_conformance, body + offset, 16);  //期望的功能一致性块
    offset += 16;
    mem_swap_cpy((uint8_t*)&connect.send_frm_size, body + offset, 2);    //发送最大尺寸
    offset += 2;
    mem_swap_cpy((uint8_t*)&connect.recv_frm_size, body + offset, 2);    //接收最大尺寸
    offset += 2;
    connect.client_win_size = body[offset];//客户机接收帧最大窗口尺寸
    offset += 1;
    mem_swap_cpy((uint8_t*)&connect.client_apdu_size, body + offset, 2);    //客户机最大可处理帧尺寸
    offset += 2;
    mem_swap_cpy((uint8_t*)&connect.connect_time, body + offset, 4);        //期望的应用链接超时时间
    offset += 4;
    connect.connect_mode = body[offset];
    offset += 1;

    ctx->apdu_rx_offset += sizeof(struct connect_request_t);

    if (connect.connect_mode >= Security_MAX){
        reject = 1;
    }

    if (reject) {
        (void)__connect_reject(pipeline);
        return 1;
    }

    ndv_memcopy((uint8_t *)&cfg_connect_cache, (uint8_t *)cfg, sizeof(struct connect_request_t));
    cfg->connect_mode = connect.connect_mode;
    default_connect_para = get_default_connect_para(channel);
    ___get_consult_info(cfg, &connect, &default_connect_para);

    switch (connect.connect_mode)
    {
        case NullSecurity:
            result = __common_process(instance, pipeline, mesg);
            break;
        case PasswordSecurity:
            result = __password_process(instance, pipeline, mesg);
            break;
        case SymmetrySecurity:
            result = __symmetry_process(instance, pipeline, mesg);
            break;
        case SignatureSecurity:
            result = __signature_process(instance, pipeline, mesg);
            break;
        default:
            break;
    }

    if (result == DL698_SEC_SUCCESS)
    {
        nd_mb_set_clientaddr(instance, channel, ctx->CA);
    }
    else
    {
        ndv_memcopy((uint8_t *)cfg, (uint8_t *)&cfg_connect_cache, sizeof(struct connect_request_t));
    }
    return 1;
}


_Static_assert(sizeof(struct connect_request_t) == 38,
               "CONNECT wire body must stay 38 bytes; get_CONNECT_Request_len "
               "and fr_handle_connect share these offsets");

int get_CONNECT_Request_len(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint16_t len = 0;
    int offset = 0;
    uint8_t *apdu = ctx->apdu_d_rx + ctx->apdu_rx_offset;

    if (ctx->apdu_len_after_decode
        < (uint32_t)ctx->apdu_rx_offset + sizeof(struct connect_request_t)) {
        return -1;
    }
    offset = 37;
    apdu += offset;
    switch (apdu[0])
    {
    case NullSecurity:
        offset += 2;
        break;

    case PasswordSecurity:
        offset += 1;
        if (ctx->apdu_len_after_decode
            > (uint32_t)(ctx->apdu_rx_offset + offset)
            && (apdu[1] == TYPE_visible_string)) {
            uint16_t available = (uint16_t)(ctx->apdu_len_after_decode
                                - (uint32_t)(ctx->apdu_rx_offset + offset));
            len = axdr_get_len(apdu + 1, available);
            if (len == 0) {
                return FRM_LEN_DEFER;
            }
            offset += len;
        } else {
            /* Not a visible-string mechanism. Let the handler reject it
             * instead of failing frame decoding. */
            return FRM_LEN_DEFER;
        }
        break;

    case SymmetrySecurity:
    case SignatureSecurity:
        offset += 1;
        apdu++;
        len += axdr_decode(TYPE_octet_string, apdu, &len);
        offset += len;
        apdu += len;
        len += axdr_decode(TYPE_octet_string, apdu, &len);
        offset += len;
        break;
    default:
        return FRM_LEN_DEFER;
    }
    return offset;
}

//给定通道号的 断开应用链接
int fr_handle_disconnect2(void * instance,  void * pipeline, struct context_698_t *ctx,  uint8_t cilent_index, uint8_t channel)
{
    if (cilent_index > 1)//终端
    {
        return -1;
    }

    if (channel > 3)//终端
    {
        return -1;
    }

    nd_mb_set_connect_timeout(instance, channel, cilent_index, 0);
    nd_mb_set_esam_connect_timeout(instance, channel, cilent_index, 0);
    nd_mb_set_connect_status(instance, channel, cilent_index, false);

    if ((nd_mb_get_connect_status(instance, channel, 0) == false)&& (nd_mb_get_connect_status(instance, channel, 1) == false))
    {
        ND_RECORD_STORAGE_DISCARD(nd_record_storage_clear_program_list(ctx->record_storage, pipeline, NULL));
    }

    return 1;
}

// 断开所有通道 应用链接
int fr_handle_disconnect_all_channel(void * instance,  void * pipeline, struct context_698_t *ctx,  uint8_t cilent_index)
{
    uint8_t i;

    for(i = 0; i< 4; i++)
    {
         fr_handle_disconnect2(instance,  pipeline, ctx, cilent_index,  i);
    }

    return 1;
}
