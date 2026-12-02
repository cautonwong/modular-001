#include <stdbool.h>
#include "components/core/fifo/fifo.h"
#include "fr_698.h"
#include "fr_698_internal.h"
#include "fr_698_esam.h"
#include "components/core/ports/meter_base.h"
#include "domain/security/security_mode.h"
#include "domain/security/security_request.h"
#include "fr_698_esam_flow.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"

static int fr_698_security_request_check(void * instance, void * pipeline);

uint8_t security_choice_from_wire(uint8_t wire_choice)
{
    switch (wire_choice) {
    case 0u:
        return ND_SECURITY_CHOICE_PLAIN;
    case 1u:
        return ND_SECURITY_CHOICE_CIPHER;
    default:
        return ND_SECURITY_CHOICE_NONE;
    }
}

uint8_t security_verification_from_wire(uint8_t wire_choice)
{
    switch (wire_choice) {
    case 0u:
        return ND_SECURITY_AUTH_SID_MAC;
    case 1u:
        return ND_SECURITY_AUTH_RN;
    case 2u:
        return ND_SECURITY_AUTH_RN_MAC;
    case 3u:
        return ND_SECURITY_AUTH_SID;
    default:
        return ND_SECURITY_AUTH_SID_MAC;
    }
}

uint8_t security_sa_from_wire(uint8_t wire_sa)
{
    switch (wire_sa) {
    case 1u:
        return ND_SECURITY_SA_WILDCARD;
    case 2u:
        return ND_SECURITY_SA_GROUP;
    case 3u:
        return ND_SECURITY_SA_BROADCAST;
    default:
        return ND_SECURITY_SA_UNICAST;
    }
}

static int security_result_to_dar(int result)
{
    switch (result) {
    case ND_DL698_SEC_DENY_RW:
        return -DAR_RW_REJECT;
    case ND_DL698_SEC_DENY_AUTH:
        return -DAR_SECURITY_AUTH_NOT_MATCH;
    case ND_DL698_SEC_DENY_AUTH_FAILED:
        return -DAR_SECURITY_AUTH_FAILED;
    case ND_DL698_SEC_DENY_OTHER:
        return -DAR_UNAUTHORIZED;
    default:
        return result;
    }
}

int fr_security_request(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint16_t len  = 0;
    int ret = 0;

    ctx->security_choice = apdu_rx[ctx->apdu_rx_offset++];
    ctx->apdu_rx_offset += axdr_decode(TYPE_octet_string, apdu_rx+ctx->apdu_rx_offset, &len);
    ctx->security_data = apdu_rx + ctx->apdu_rx_offset;
    ctx->security_data_len = len;
    ctx->apdu_rx_offset += len;
    ctx->verification_choice = apdu_rx[ctx->apdu_rx_offset++];

    if(ctx->verification_choice > ND_SECURITY_AUTH_SID){
        return -1;
    }
    ctx->apdu_len_valid = ctx->apdu_rx_offset;
    ret = fr_698_security_request_check(instance, pipeline);
    if(ret > 0){
        if ((SECURITY_CHOICE_1_Ciphertext == ctx->security_choice)
            ||(SECURITY_CHOICE_0_Plaintext  == ctx->security_choice)){
            ret = fr_698_esam_verify(instance, pipeline, mesg);
            ctx->apdu_rx_offset = ctx->security_data - apdu_rx;
            if(ret < 0)
            {
                ret = -DAR_UNAUTHORIZED;
            }
            return ret;
        }
        return -DAR_UNAUTHORIZED;
    }
    return ret;
}

//判断安全模式字是否符合要求   明文	明文+数据验证码	  密文	  密文+数据验证码
// cmd : 0 get, 1 set, 2 action
int security_mode_word_check(void * instance, void * pipeline, uint8_t cmd, uint32_t oad)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    nd_dl698_security_access_t access;
    int result;

    (void)instance;
    if ((ctx->security_port == NULL) || (ctx->security_port->mode_check == NULL)) {
        return -DAR_SECURITY_AUTH_NOT_MATCH;
    }

    access.oad = oad;
    access.cmd = cmd;
    access.security_choice = ctx->security_choice;
    access.verification_choice = ctx->verification_choice;
    access.client_index = CA_TYPE_TER(ctx->CA) ? 1 : 0;
    access.channel_is_ir = (ctx->channel == FR_698_CHL_IR) ? 1 : 0;
    access.scratch = ctx->apdu_cache;

    result = ctx->security_port->mode_check(ctx->security_ctx, &access);
    return security_result_to_dar(result);
}

uint8_t fr_698_current_connect_status_get(void * instance, void *, uint8_t client_index)
{
    uint8_t rlt = 0, i;
    uint8_t comm_chn[4] = { FR_698_CHL_IR, FR_698_CHL_RS485_1,  FR_698_CHL_PLC,  FR_698_CHL_RS485_2 };

    if(!nd_mb_get_valid(instance))
    {
        return 0;
    }

    for (i = 0; i < (sizeof(comm_chn) / sizeof(comm_chn[0])); i++)
    {
        if (nd_mb_get_current_connect_channel(instance, client_index) == comm_chn[i])
        {
            break;
        }
    }
    if (i >= 4)
    {
        return 0;
    }

    rlt |= nd_mb_get_connect_status(instance, i, client_index);

    return rlt;
}

//返回 : 1 成功；     0 不需要应答；     ＜ 0 错误dar ；
static int fr_698_security_request_check(void * instance, void * pipeline)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t* data = ctx->security_data;
    nd_dl698_security_req_t req;
    int result;

    (void)instance;
    if ((ctx->security_port == NULL) || (ctx->security_port->request_check == NULL)) {
        return -DAR_UNAUTHORIZED;
    }

    req.security_choice = security_choice_from_wire(ctx->security_choice);
    req.verification_choice =
        security_verification_from_wire(ctx->verification_choice);
    req.client_index = CA_TYPE_TER(ctx->CA) ? 1 : 0;
    req.sa_type = security_sa_from_wire((uint8_t)SA_TYPE(ctx->SA));
    req.channel_is_ir = (ctx->channel == FR_698_CHL_IR) ? 1 : 0;
    req.report_response = (ctx->service == SECURITY_Response)
                          && (data[0] == REPORT_Response);
    req.get_request = (data[0] == GET_Request);
    req.oad = ((uint32_t)data[3] << 24) | ((uint32_t)data[4] << 16)
              | ((uint32_t)data[5] << 8) | data[6];

    result = ctx->security_port->request_check(ctx->security_ctx, &req);
    return security_result_to_dar(result);
}

uint32_t fr_698_current_esam_timeout_get(void * instance, void *, uint8_t client_index)
{
    uint8_t i = 0;

    uint8_t comm_chn[4] = { FR_698_CHL_IR, FR_698_CHL_RS485_1,  FR_698_CHL_PLC,  FR_698_CHL_RS485_2 };

    for (i = 0; i < (sizeof(comm_chn) / sizeof(comm_chn[0])); i++)
    {
        if (nd_mb_get_current_connect_channel(instance, client_index) == comm_chn[i])
        {
            break;
        }
    }

    if(i >= 4)
    {
        return 0;
    }

    return nd_mb_get_esam_connect_timeout(instance, i, client_index);
}

uint8_t fr_698_current_channel_num_get(void * instance, void * pipeline)
{
    uint8_t i = 0;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);

    uint8_t client_index = 0;
    uint8_t comm_chn[4] = { FR_698_CHL_IR, FR_698_CHL_RS485_1,  FR_698_CHL_PLC,  FR_698_CHL_RS485_2 };

    if (CA_TYPE_TER(ctx->CA))//终端
    {
        client_index = 1;
    }

    for (i = 0; i < (sizeof(comm_chn) / sizeof(comm_chn[0])); i++)
    {
        if (nd_mb_get_current_connect_channel(instance, client_index) == comm_chn[i]) // 应用连接时
        {
            break;
        }
    }

    return i;
}
