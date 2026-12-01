#include "components/core/types/type_def.h"
#include <stdbool.h>
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"

#ifndef n_assert
#define n_assert(x) ((void)0)
#endif
#include "components/core/fifo/fifo.h"
#include "components/core/ports/record_storage.h"
#include "application/adapters/dl645/fr_645_context.h"
#include "application/adapters/dl645/fr_645.h"
#include "645id_table.h"
#include "fr_645_report.h"
#include <string.h>
#include "application/adapters/dl645/fr_645_matcher.h"
#include "application/adapters/dl645/fr_645_pack.h"
#include "application/adapters/dl645/fr_645_data.h"
#include "application/adapters/dl645/fr_645_addr.h"
#include "application/adapters/dl645/fr_645_password.h"
#include "components/core/ports/resource_access.h"
#define FR_645_PID_MSTA 12
#define FR_645_PID_RX_698 14
#define FR_645_PID_TX_698 15
#define FR_645_PID_PLC_RX 24
#define FR_645_PID_PLC_TX 25
#define FR_645_PID_IR_RX 26
#define FR_645_PID_4852_RX 28
#define FR_645_PID_RX_645 60
#define FR_645_CHL_IR 0
#define FR_645_CHL_RS485_1 1
#define FR_645_CHL_PLC 2
#define FR_645_CHL_RS485_2 3
#define FR_645_PASSWORD_EN 0x0002




int fr_decode_645_11(void *, void *, nd_dl645_msg_t*)
{
    return 1;
}

int fr_encode_645_11(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);

    (void)instance;
//    struct fifo_t* fifo = (struct fifo_t*)nd_pipeline_in_queue(pipeline);
    //memcpy(instance->cache, mesg, sizeof(nd_dl645_msg_t));
    uint8_t* p= ctx->apdu_cache + sizeof(nd_dl645_msg_t);//���������ʼ
    uint32_to_buf_lsb(mesg->id, p);
    if (mesg->len > 4)
    {
        fifoBuf_getData((struct fifo_t*)nd_pipeline_in_queue(pipeline), p + 4, mesg->len - 4);
    }

    return 1;
}
int fr_decode_645_08(void *, void *, nd_dl645_msg_t*)
{
    return 0;
}

int fr_encode_645_86(void *, void *, nd_dl645_msg_t*)
{
    return 1;
}

int fr_decode_645_86(void *, void *, nd_dl645_msg_t*)
{
    return 1;
}










int fr_rx_645_end(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{

    //uint8_t cs = fifoBuf_getByte(ififo);
    //n_assert(ctx->cs == cs);

    //uint8_t tail = fifoBuf_getByte(ififo);
    //n_assert(tail == 0x16);

    fr_pack_645_head(instance, pipeline, mesg);
    fr_pack_645_data(instance, pipeline, mesg);
    fr_pack_645_tail(instance, pipeline, mesg);
    return 0;
}

static int fr_pack_645_check(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{
    (void)instance;
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    (void)pipeline;
    (void)mesg;
    return ctx->mbase_valid ? 1 : -1;
}



static unsigned char Password_Check(void * instance, unsigned char* Pass, struct context_645_t* ctx )
{
    const nd_resource_port_t *port = ctx->resource;

    uint32_t s_index = 0;
    uint8_t Buf[4]={0,};

    s_index = ctx->password_index(instance, *Pass);

    nd_get_index_port(port, s_index, (uint8_t*)&Buf[0], 4);
    return fr_645_password_matches(Pass, Buf);
}
const uint32_t CODE dl645_ir_readable_id[] =
{
    0x04000401,
    0x04000402,
    0x04800004,
    0x0400010C,
    0x04000101,
    0x04000102, /*时间*/
    0x00900200, /*当前剩余金额*/
};

//红外权限判断
unsigned char Dl645_IR_chl_Check(void * instance, uint32_t id, uint8_t chl, struct context_645_t* ctx)
{
    (void)instance;
    uint8_t i;
    if(chl != FR_645_CHL_IR)
    {
        return true;
    }

    if(((*ctx->metertype & FR_645_PASSWORD_EN) == 0) && (*ctx->infrared_auth_timeout == 0) && (*ctx->factor_mode == false))//红外通道必须在红外认证有效期间进行操作。
    {

        if (0x00000000 == (id & 0xFF0000FF))
        {
            return true;
        }
        if(id != 0xFFFFFFFF)
        {
            for (i = 0; i < eleof(dl645_ir_readable_id); i++)
            {
                if((id) == dl645_ir_readable_id[i])
                {
                    return true;
                }
            }
        }

        return false;
    }
    else
    {
        return true;
    }

}



unsigned char Cmp_Password(void * instance, unsigned char* Addr, struct context_645_t* ctx )
{

    if((*ctx->factor_mode == true ))
    {
        return 0;
    }

	if( (*Addr == 0x02) && (*ctx->pass02_err_cnt < 3) )
	{
		if( Password_Check( instance, Addr, ctx ) == 1 )
		{
			(*ctx->pass02_err_cnt)++;
			return 1;
		}
		else
		{
			*ctx->pass02_err_cnt = 0;
			return 0;
		}
	}
	else if( (*Addr == 0x04) && (*ctx->pass04_err_cnt < 3) )
	{
		if( Password_Check( instance, Addr, ctx ) == 1 )
		{
			(*ctx->pass04_err_cnt)++;
			return 1;
		}
		else
		{
			*ctx->pass04_err_cnt = 0;
			return 0;
		}
	}
	else
		return 1;
}
static int __fr_segment_tx_645_handle(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t segment_no = 0;
    uint8_t data[10] ={0};
    uint8_t data_id[4] = {0x01, 0x15, 0x00, 0x04};

    if((ctx->ctrl == 0x12) && (ctx->segment_tx)){
        //fifoBuf_getData(fifo, apdu_rx,  2);
        //handle_scrambler(instance, pipeline, mesg);

        if (ctx->report_stat_follow_flag)
        {
            memcpy((unsigned char*)&data[0], data_id, 4);
        }
        else
        {
            memcpy((unsigned char*)&data[0], apdu_rx+10, 4);
        }
        segment_no = apdu_rx[10 + 4];


        if(segment_no == (ctx->segment_tx_no + 1))
        {
            ctx->segment_tx_no++;
            ctx->segment_tx = 1;
            mesg->len = fifoBuf_getUsed(&ctx->apdu);
            mesg->ctrl =  ctx->ctrl | 0x80;
            if (mesg->len > ctx->follow_segment_MaxLen)//后续帧
            {
                mesg->len = ctx->follow_segment_MaxLen;
                mesg->ctrl |= FOLLOW_FRAM_FLAG;
            }
            else //结束
            {
                //ctx->segment_tx_no = 0;
                //ctx->segment_tx = 1;
            }

            fifoBuf_update_rd(&ctx->apdu, 4, 0);
            mesg->len+=4;
            memcpy(ctx->apdu.buf_ptr + ctx->apdu.rd, data, 4);

            fr_rx_645_end(instance, pipeline, mesg);

            return 1;
        }
        else
        {
            ctx->segment_tx_no = 0; //异常应答
            ctx->segment_tx = 0;
            ctx->report_stat_follow_flag = 0;
            mesg->ctrl = ctx->ctrl | 0xC0;
            mesg->len = 1;
            *ctx->apdu_tx = 1+0x33;
            fr_rx_645_end(instance, pipeline, mesg);
        }

    }
    ctx->segment_tx = 0;
    ctx->segment_tx_no = 0;
    ctx->report_stat_follow_flag = 0;
    ctx->first_segment_MaxLen = MAX_READ_DATAFILED_LEN;
    ctx->follow_segment_MaxLen = MAX_READ_DATAFILED_LEN;

    return 0;
}

int fr_gatekeeper_645_server(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_in_queue(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    int8_t ERRBYTE=0;//data[8]={0},
    uint16_t tx_len = 0, RemotCtrResult=0;
    uint8_t tx_len_byte = 0;
uint32_t ID=0;
    nd_dl645_request_t req;
    uint8_t buffer[10] = {0};
    int ret = 0;

//    int err_no = 0;

    if(0 == fr_pack_645_check(instance, pipeline, mesg)){
        fifoBuf_removeData(fifo, ctx->min_len + 2);
        return -1;
    }

    switch(nd_pipeline_id(pipeline))
    {
        case FR_645_PID_IR_RX:
            ctx->channel = FR_645_CHL_IR;
            break;
        case FR_645_PID_RX_698:
        case FR_645_PID_RX_645:
            ctx->channel = FR_645_CHL_RS485_1;
            break;
        case FR_645_PID_PLC_RX:
            ctx->channel = FR_645_CHL_PLC;
            break;
        case FR_645_PID_4852_RX:
            ctx->channel = FR_645_CHL_RS485_2;
            break;
        default:
            ctx->channel = FR_645_CHL_IR;
    }

    if((ctx->channel == FR_645_CHL_IR) || (ctx->channel == FR_645_CHL_RS485_1))
    {
        if(ctx->channel == FR_645_CHL_IR)  *ctx->backlight_tmr = 2* (*ctx->lcd_autodis_list_num) * (*ctx->lcd_autodis_keep_sec);
        *ctx->commdisp_ir485 = 2;
    }
    else if(ctx->channel == FR_645_CHL_PLC)
    {
        *ctx->commdisp_plc = 2;
    }


    ctx->apdu_rx_offset = 0;
    ctx->apdu_rx_len = ctx->len;

    fifoBuf_getData(fifo, apdu_rx, ctx->min_len);


    ctx->first_segment_MaxLen = MAX_READ_DATAFILED_LEN;
    //ctx->follow_segment_MaxLen = MAX_READ_DATAFILED_LEN;

    if ((ctx->ctrl != 0x12) || (ctx->apdu.buf_ptr == NULL))
    {
        fifoBuf_init(&ctx->apdu, ctx->apdu_tx, max_apdu_cache_645);
        ctx->segment_tx_no = 0;
        ctx->segment_tx = 0;
        ctx->report_stat_follow_flag = 0;

        ctx->first_segment_MaxLen = MAX_READ_DATAFILED_LEN;
        ctx->follow_segment_MaxLen = MAX_READ_DATAFILED_LEN;
    }

    for(int i = 0; i < ctx->apdu_rx_len; i++){
        apdu_rx[i+10] = apdu_rx[i+10] - 0x33;
    }

     memcpy(buffer, apdu_rx + 1, 6);
    //地址信息
    if(( fr_645_addr_match(buffer, ctx->tsa, 0) == 0 ))
    {
        ctx->SA = SA_TYPE_SINGLE645;  //实际地址
    }
    else if(( fr_645_addr_match(buffer, ctx->tsa, 1) == 0 ))
    {
        ctx->SA = SA_TYPE_GENERAL645;  //通配
    }
    else if((fr_645_addr_all(buffer, 0x99) == 0))
    {
        ctx->SA = SA_TYPE_BROADECAST645;  //  99 广播
    }
    else
    {
        return -1; //不响应
    }


    memcpy((unsigned char*)&ID, apdu_rx+10, 4);

    req.channel = ctx->channel;
    req.rx_len = ctx->apdu_rx_len;
    req.tx = ctx->apdu_tx;
    req.tx_len = &tx_len_byte;

    switch (ctx->ctrl)
    {
        case 0x01:  //97读 升级
            tx_len_byte = (uint8_t)tx_len;
            req.action = ND_DL645_UPGRADE_IMAGE_READ;
            req.rx = apdu_rx + 10;
            ERRBYTE = ctx->object_port->upgrade(ctx->object_ctx, ctx, &req);
            tx_len = tx_len_byte;
            break;
        case 0x04:  //97写 升级
            tx_len_byte = (uint8_t)tx_len;
            req.action = ND_DL645_UPGRADE_IMAGE_WRITE;
            req.rx = apdu_rx + 10;
            ERRBYTE = ctx->object_port->upgrade(ctx->object_ctx, ctx, &req);
            tx_len = tx_len_byte;
            break;

        case 0x03:  //安全认证
            tx_len_byte = (uint8_t)tx_len;
            req.action = ND_DL645_SECURITY_AUTHENTICATE;
            req.rx = apdu_rx + 10;
            ERRBYTE = ctx->object_port->security(ctx->object_ctx, ctx, &req);
            tx_len = tx_len_byte;
            break;
        case 0x08:  //广播校时
            req.action = ND_DL645_OTHER_TIME_ADJUST;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->other(ctx->object_ctx, ctx, &req);//无需应答
            break;
        case 0x11:  //读数据
            if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 1) == 0 )
            {
                tx_len_byte = (uint8_t)tx_len;
                req.action = ND_DL645_READ_DI;
                req.rx = apdu_rx + 10;
                ERRBYTE = ctx->object_port->read_di(ctx->object_ctx, ctx, &req);
                tx_len = tx_len_byte;
            }
            else
                return -1;
            break;
        case 0x12: //后续帧
            if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 0) == 0 )
            {
                if(__fr_segment_tx_645_handle(instance, pipeline, mesg))
                {
                    return -1; //不应答
                }
            }

            return 0;
            break;
        case 0x13://读地址
            if((fr_645_addr_all( (unsigned char*)&apdu_rx[1], 0xAA ) == 0) && (apdu_rx[9] == 0))
            {
                memcpy(ctx->apdu_tx, ctx->tsa, 6);
                tx_len = 6;
                ERRBYTE = 0;
            }
            else
                return -1;
            break;
        case 0x14:  //写数据
            memcpy((unsigned char*)&ctx->password[0], apdu_rx + 10 + 4, 4);//拷贝密码
            memcpy((unsigned char*)ctx->handler_code, apdu_rx + 10 + 4 + 4, 4);
            if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 0) == 0 )
            {
                tx_len_byte = (uint8_t)tx_len;
                req.action = ND_DL645_WRITE_DI;
                req.rx = apdu_rx + 10;
                ERRBYTE = ctx->object_port->write_di(ctx->object_ctx, ctx, &req);
                tx_len = tx_len_byte;
                if(ERRBYTE == 0)
                {
                    ND_RECORD_STORAGE_DISCARD(nd_record_storage_trigger_645_record(ctx->record_storage, ID, 0));
                    tx_len = 0;
                }
                else
                {
                    tx_len = 1;
                    *ctx->apdu_tx = ERRBYTE;
                }
            }
            else if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 1) == 0 )   //支持全A进厂内
            {

                if(ID == 0xA8000100)
                {
                    tx_len_byte = (uint8_t)tx_len;
                    req.action = ND_DL645_WRITE_DI;
                    req.rx = apdu_rx + 10;
                    ERRBYTE = ctx->object_port->write_di(ctx->object_ctx, ctx, &req);
                    tx_len = tx_len_byte;
                    if(ERRBYTE == 0)
                    {
                        ND_RECORD_STORAGE_DISCARD(nd_record_storage_trigger_645_record(ctx->record_storage, ID, 0));
                        tx_len = 0;
                    }
                    else
                    {
                        tx_len = 1;
                        *ctx->apdu_tx = ERRBYTE;
                    }
                }
                else
                    return -1;
            }
            else
                return -1;
            break;
        case 0x15:  //写通信地址
            req.action = ND_DL645_OTHER_WRITE_ADDRESS;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->other(ctx->object_ctx, ctx, &req);
            break;
        case 0x16:  //冻结
            req.action = ND_DL645_FREEZE_RECORD;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->freeze(ctx->object_ctx, ctx, &req);
            break;
        case 0x17:  //修改波特率
            req.action = ND_DL645_OTHER_SET_BAUD;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->other(ctx->object_ctx, ctx, &req);
            break;
        case 0x1A:  //电表清零
            memcpy((unsigned char*)&ctx->password[0], apdu_rx + 10, 4);//拷贝密码
            tx_len_byte = (uint8_t)tx_len;
            req.action = ND_DL645_CLEAR_METER;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->clear(ctx->object_ctx, ctx, &req);
            tx_len = tx_len_byte;
            break;
        case 0x1B:  //事件清零
            memcpy((unsigned char*)&ctx->password[0], apdu_rx + 10, 4);//拷贝密码
            tx_len_byte = (uint8_t)tx_len;
            req.action = ND_DL645_CLEAR_EVENTS;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->clear(ctx->object_ctx, ctx, &req);
            tx_len = tx_len_byte;
            break;
        case 0x1C:  //远程控制
            memcpy((unsigned char*)&ctx->password[0], apdu_rx + 10, 4);//拷贝密码

            tx_len_byte = (uint8_t)tx_len;
            req.action = ND_DL645_CONTROL_REMOTE;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->control(ctx->object_ctx, ctx, &req);
            tx_len = tx_len_byte;
            break;
        case 0x1D:  //多功能口控制
            req.action = ND_DL645_CONTROL_MULTIPORT;
            req.rx = apdu_rx;
            ERRBYTE = ctx->object_port->control(ctx->object_ctx, ctx, &req);
            break;
        case 0x1F:  //飞腾扩展
            if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 0) == 0 )
            {
                tx_len_byte = (uint8_t)tx_len;
                req.action = ND_DL645_OTHER_VENDOR;
                req.rx = apdu_rx + 10;
                ERRBYTE = ctx->object_port->other(ctx->object_ctx, ctx, &req);
                tx_len = tx_len_byte;
            }
            else
                return -1;
            break;
        case 0xfa:
            if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 0) == 0 )
            {
                tx_len_byte = (uint8_t)tx_len;
                req.action = ND_DL645_UPGRADE_FILE;
                req.rx = apdu_rx + 11;
                ERRBYTE = ctx->object_port->upgrade(ctx->object_ctx, ctx, &req);
                tx_len = tx_len_byte;
            }
            else
                return -1;
            break;
        case 0x60:  //ft校表读命令
            if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 1) == 0 )
            {
                tx_len_byte = (uint8_t)tx_len;
                req.action = ND_DL645_READ_CALIBRATION;
                req.rx = apdu_rx + 10;
                ERRBYTE = ctx->object_port->read_di(ctx->object_ctx, ctx, &req);
                tx_len = tx_len_byte;
            }
            else
                return -1;
            break;
            break;
        case 0x61:  //ft校表写命令
            if( fr_645_addr_match((unsigned char*)&apdu_rx[1], ctx->tsa, 1) == 0 )
            {
                tx_len_byte = (uint8_t)tx_len;
                req.action = ND_DL645_WRITE_CALIBRATION;
                req.rx = apdu_rx + 10;
                ERRBYTE = ctx->object_port->write_di(ctx->object_ctx, ctx, &req);
                tx_len = tx_len_byte;
            }
            else
                return -1;
            break;
        default:
            ERRBYTE = RS_ERR_ID;
            break;
    }

    if(ERRBYTE == 0)
    {
        mesg->ctrl = ctx->ctrl | 0x80;
    }
    else if(ERRBYTE == -1)  //不应答
    {
        return -1;
    }
    else
    {
        mesg->ctrl = ctx->ctrl | 0xC0;
        if((ctx->ctrl == 0x1C) && (*(apdu_rx+10) == 0x01) && (*(apdu_rx+11) == 0x98))   //增加新标准应答方式
        {
            tx_len = 2;
            *ctx->apdu_tx = (uint8_t)RemotCtrResult;
            *(ctx->apdu_tx+1) = (uint8_t)((RemotCtrResult & 0xFF00)>>8);
        }
        else if ((ctx->ctrl == 0x03)) //长度及错误字内部已处理
        {

        }
        else
        {
            tx_len = 1;
            *ctx->apdu_tx = ERRBYTE;
        }
    }

    ctx->apdu.wr = tx_len;
    ctx->ctrl = mesg->ctrl;
    mesg->len = fifoBuf_getUsed(&ctx->apdu);
    if (mesg->len > ctx->first_segment_MaxLen){   //后续帧
        mesg->len = ctx->first_segment_MaxLen ;
        mesg->ctrl |= FOLLOW_FRAM_FLAG;
        ctx->segment_tx_no = 0;
        ctx->segment_tx = 1;
    }
    else
    {
        ctx->segment_tx_no = 0;
        ctx->segment_tx = 0;

        ret = report_push_data_judge(instance, &ctx->apdu_tx[tx_len],  ctx);
        if(ret > 0)
        {
            ctx->apdu.wr += ret;
            ctx->segment_tx = 1;
            ctx->report_stat_follow_flag = 1;
            mesg->ctrl |= FOLLOW_FRAM_FLAG;
        }
    }

    fr_rx_645_end(instance, pipeline, mesg);
    return 0;

}

int fr_rx_645_entry(void *, void * pipeline, nd_dl645_msg_t*)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_in_queue(pipeline);
    ctx->step = 0;
    uint16_t rd = fifo->rd;
    int r = ringbuffer_filter(fifo, __matcher_645, ctx);
    if (r > 0){
        n_assert(r == ctx->min_len);
#ifdef WIN32
        log_hex(fifo->buf_ptr + fifo->rd, fifo->wr - fifo->rd);
#endif
        return 1;
    }else{
        fifo->rd = rd;
    }
    return r;

}



int fr_tx_645_end(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{

    //todo  ���Ƿ�Ҫ����
    fr_pack_645_head(instance, pipeline, mesg);
    fr_pack_645_data(instance, pipeline, mesg);
    fr_pack_645_tail(instance, pipeline, mesg);

    return 0;
}

int fr_tx_645_entry(void *, void *, nd_dl645_msg_t* mesg)
{
//    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
//    struct fifo_t* ififo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_in_queue(pipeline);
//    uint16_t len = 0;

    if (mesg != NULL)
    {
        return 1;
    }

    return -1;
}

