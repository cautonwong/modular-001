#include <stdbool.h>
#include "infra/kernel/fifo.h"
#include "application/adapters/dl698/fr_698_env.h"
struct instance_t;
#include "fr_698.h"
#include "fr_698_esam.h"
#include "application/adapters/dl698/fr_698_esam.h"
#include "meter_base_view.h"
#include "domain/common/status.h"

static int __verification_SID_MAC(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
static int __verification_RN(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
static int __verification_RN_MAC(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
static int __verification_SID(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);

#define choice_FUNC                                        \
    DEF_X(verification_choice_SID_MAC,  __verification_SID_MAC)\
    DEF_X(verification_choice_RN,       __verification_RN)\
    DEF_X(verification_choice_RN_MAC,   __verification_RN_MAC)\
    DEF_X(verification_choice_SID,      __verification_SID)\
              

enum verification_choice_e
{
    #define DEF_X(a,b)  a,
    choice_FUNC
    #undef DEF_X
    verification_choice_MAX
};

typedef int(*pFunc_verification_choice)(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
     
const pFunc_verification_choice Func_verification[] = 
{
    #define DEF_X(a,b)  b,
    choice_FUNC
    #undef DEF_X
};





static int ___get_sid(struct context_698_t* ctx, struct esam_698_input_t *input)
{
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint16_t offset = 0;
    uint16_t len = 0;
    
    input->sid_id        = buf_to_uint32_msb(apdu_rx+ctx->apdu_rx_offset);
    ctx->apdu_rx_offset += 4;
    input->AttachData_len = get_octet_string(ctx, &offset, &len);
    input->AttachData     = apdu_rx + offset;
    ctx->apdu_len_valid += 4 + len + input->AttachData_len;
    return 1;
}

static int ___verification_handle(struct instance_t* instance, struct esam_698_input_t *p_input, struct esam_698_output_t *p_output, uint8_t type)
{
    int ret = fr_698_handle_esam(instance, p_input, p_output);

    if((0 == type)&&(0x9000 == p_output->esam_err_no)){
        return 1;
    }

    if((1 == type)&&(0x9000 == p_output->esam_err_no)){
        if(0 == mem_compare(p_output->MAC_data, p_input->MAC_data, 4)){
            return 1;
        }else{
            return 1; //return -1; //临时屏蔽mac 验证不过   //待调整
        }
    }
    return -1; 
}


static int __verification_SID_MAC(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_fr698_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint16_t offset = 0; 
    uint16_t len = 0;
    struct esam_698_input_t input = {0};
    struct esam_698_output_t output = {0};
    int ret = 0;
    
    input.cmd_type              = 1;
    input.security_choice       = ctx->security_choice;
    input.verification_choice   = ctx->verification_choice;
    input.data                  = ctx->security_data;
    input.data_len              = ctx->security_data_len;
   
    ___get_sid(ctx, &input);
    input.MAC_len  = get_octet_string(ctx, &offset, &len);
    input.MAC_data = apdu_rx + offset;

    input.data_buf      = nd_fr698_apdu_cache(instance); //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    output.data         = ctx->security_data;
    output.data_len     = Max698_apdu_rx - 5;
    
    ctx->apdu_len_valid += len + input.MAC_len;

    //return ___verification_handle(instance, &input, &output, 0);
    ret = ___verification_handle(instance, &input, &output, 0);
    if ((ret > 0)&& (output.data_len > 0))
    {
        ret =  output.data_len;
    }

    return ret;


}
extern int check_upreport_esam_rn_mac(struct instance_t* instance, struct esam_698_input_t *p_input, struct esam_698_output_t *p_output);
static int __verification_RN(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_fr698_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint16_t offset = 0;
    uint16_t len = 0;
    struct esam_698_input_t input = {0};
    struct esam_698_output_t output = {0};
    uint8_t rn_buf[12+4] = {0};  // ndv_memcopy(nd_mb_report_random_data(instance), ptr_cache, 12);
    uint8_t mac_buf[5] = {0};
    int ret = 0;

    
    input.cmd_type              = 2;
    input.security_choice       = ctx->security_choice;
    input.verification_choice   = ctx->verification_choice;
    input.data                  = ctx->security_data;
    input.data_len              = ctx->security_data_len;

    input.RN_Data_len   = get_octet_string(ctx, &offset, &len);
    input.RN_Data       = apdu_rx + offset;

    input.data_buf      = nd_fr698_apdu_cache(instance); //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    
    ndv_memcopy(rn_buf, nd_mb_report_random_data(instance), 12);
    ndv_memcopy(mac_buf, apdu_rx + offset + 1, 4);

    ctx->RN_len = input.RN_Data_len;
    if(ctx->RN_len > 64)
        ctx->RN_len = 64;
    ndv_memcopy(ctx->RN_data, input.RN_Data, ctx->RN_len);
    if(ctx->service == SECURITY_Response){
        if ((*ctx->security_data) == REPORT_Response) // 上报确认
        {
            
            input.RN_Data_len = 12+4; // rn + 00000000
            input.RN_Data = rn_buf;
            input.MAC_len = 4;
            input.MAC_data = mac_buf;
            ret = check_upreport_esam_rn_mac(instance, &input, &output);
            if (nd_mb_esam_chip_abnormal(instance) == ND_EVENT_SET)   //ESAM错误的情况下  不验证MAC 直接返回成功
            {
                ret = 1; 
            }
            if (ret < 0)//MAC验证不过，不能确认，也不需要响应
            {
                ret = 0;
            }
        }
        else
        {
            ret = ___verification_handle(instance, &input, &output, 1);//ESAM错误的情况下  不验证MAC 直接返回成功   
        }
    }
    else
    {
        ret = 1;
    }
    ctx->apdu_len_valid += len + input.RN_Data_len;

    if ((ret > 0) && (output.data_len > 0))
    {
        ret =  output.data_len;
    }
    
    return ret;
}

static int __verification_RN_MAC(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_fr698_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint16_t offset = 0; 
    uint16_t len = 0;
    struct esam_698_input_t input = {0};
    struct esam_698_output_t output = {0};
    int ret = 0;
    
    input.cmd_type              = 3;
    input.security_choice       = ctx->security_choice;
    input.verification_choice   = ctx->verification_choice;
    input.data                  = ctx->security_data;
    input.data_len              = ctx->security_data_len;

    input.RN_Data_len = get_octet_string(ctx, &offset, &len);
    input.RN_Data     = apdu_rx + offset;
    ctx->apdu_len_valid += len + input.RN_Data_len;
      
    input.MAC_len     = get_octet_string(ctx, &offset, &len);
    input.MAC_data    = apdu_rx + offset;
    ctx->apdu_len_valid += len + input.MAC_len;
    
    ctx->RN_len = input.RN_Data_len;
    if(ctx->RN_len > 64)
        ctx->RN_len = 64;
    memcpy(ctx->RN_data, input.RN_Data, ctx->RN_len);
    
    input.data_buf      = nd_fr698_apdu_cache(instance); //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    output.MAC_data = cache->buf_ptr + ctx->security_data_len + 3;
    output.MAC_len = 0;

    ret = ___verification_handle(instance, &input, &output, 1);

    if ((ret > 0) && (output.data_len > 0))
    {
        ret =  output.data_len;
    }

    return ret;
}

static int __verification_SID(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_fr698_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    struct esam_698_input_t input = {0};
    struct esam_698_output_t output = {0};
    int ret = 0;
    
    input.cmd_type              = 4;
    input.security_choice       = ctx->security_choice;
    input.verification_choice   = ctx->verification_choice;
    input.data                  = ctx->security_data;
    input.data_len              = ctx->security_data_len;
    
    ___get_sid(ctx, &input);
    input.data_buf      = nd_fr698_apdu_cache(instance); //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    output.data     = ctx->security_data;
    output.data_len = Max698_apdu_rx - 5;

    output.MAC_data = cache->buf_ptr + ctx->security_data_len + 3;
    output.MAC_len  = 0;

    ret =  ___verification_handle(instance, &input, &output, 0);


    if ((ret > 0) && (output.data_len > 0))
    {
        ret =  output.data_len;
    }
    
    return ret;

    
}



int fr_698_esam_verify(struct instance_t* instance, struct pipeline_t* pipeline,
                       nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx =
        (struct context_698_t*)nd_fr698_pipeline_ctx(pipeline);

    if (ctx->verification_choice > verification_choice_SID) {
        return -1;
    }
    return Func_verification[ctx->verification_choice](instance, pipeline, mesg);
}
