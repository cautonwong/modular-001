#include <stdbool.h>
#include "components/core/fifo/fifo.h"
#include "fr_698.h"
#include "dl698_time.h"
#include "components/core/ports/meter_base.h"
#include "fr_698_internal.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"
#include <string.h>

/* CRC-16/X-25: reflected polynomial 0x8408, init 0xffff, final xor 0xffff.
 * Known vector: "123456789" -> 0x906e after nd698_crc16_finish. */
uint16_t nd698_crc16(uint16_t crc, uint8_t byte)
{
    crc = (uint16_t)(crc ^ byte);
    for (uint8_t i = 0; i < 8; i++) {
        crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0x8408u)
                         : (uint16_t)(crc >> 1);
    }
    return crc;
}

uint16_t nd698_crc16_finish(uint16_t crc)
{
    return (uint16_t)(crc ^ 0xFFFFu);
}

enum nd698_frame_result nd698_frame_step(struct context_698_t *ctx,
                                         uint8_t byte)
{
    switch (ctx->rx_phase)
    {
    case ND698_RX_HEADER://帧头68判断
        if (byte != 0x68){
            ctx->err_n++;
            ctx->err_type = 1;
            return ND698_FRAME_REJECT;
        }
        ctx->rx_phase = ND698_RX_LEN_LO;
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_LEN_LO:
        ctx->hcs = nd698_crc16(0xffff, byte);
        ctx->fcs = nd698_crc16(0xffff, byte);
        ctx->min_len = byte;
        ctx->rx_phase = ND698_RX_LEN_HI;
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_LEN_HI:
        ctx->hcs = nd698_crc16(ctx->hcs, byte);
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        ctx->min_len |= (byte << 8);
        ctx->min_len &= 0x3fff;
        //bit14：帧数据长度单位，0 表示帧数据长度单位为字节，1 表示帧数据长度单位为千字节；
        ctx->len_unit = (byte & 0x40) >> 6;
        if (ctx->min_len < 11){
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_n++;
            ctx->err_type = 2;
            return ND698_FRAME_REJECT;
        }
        ctx->rx_phase = ND698_RX_CTRL;
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_CTRL:
        ctx->hcs = nd698_crc16(ctx->hcs, byte);
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        if ( (FC_CODE(byte) != 1) && (FC_CODE(byte) != 3)){
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_type = 3;
            return ND698_FRAME_REJECT;
        }
        ctx->ctrl = byte;//控制域
        ctx->rx_phase = ND698_RX_SA;
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_SA:
        ctx->hcs = nd698_crc16(ctx->hcs, byte);
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        ctx->SA = byte;//SA
        ctx->sa_type_raw = (uint8_t)get_addr_type(ctx->SA);
        ctx->index = 0;
        ctx->rx_phase = ND698_RX_ADDR;
        if(SA_LOGIC_TYPE(ctx->SA)){
            ctx->rx_phase = ND698_RX_LA;
        }
        return ND698_FRAME_NEED_MORE;

    case ND698_RX_LA: //扩展逻辑地址处理
        ctx->hcs = nd698_crc16(ctx->hcs, byte);
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        ctx->LA = byte;
        ctx->index = 0;
        ctx->rx_phase = ND698_RX_ADDR;
        return ND698_FRAME_NEED_MORE;

    case ND698_RX_ADDR:
        ctx->hcs = nd698_crc16(ctx->hcs, byte);
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        if (ctx->index == SA_LEN(ctx->SA) + 1){
            ctx->CA = byte;
            ctx->rx_phase = ND698_RX_HCS_LO;
        }else{
            ctx->addr[ctx->index++] = byte;
        }
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_HCS_LO:
        ctx->hcs = nd698_crc16_finish(ctx->hcs);
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        if (byte != (ctx->hcs & 0xff)){
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_n++;
            ctx->err_type = 4;
            return ND698_FRAME_REJECT;
        }
        ctx->rx_phase = ND698_RX_HCS_HI;
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_HCS_HI:
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        if (byte != ((ctx->hcs >> 8) & 0xff)){
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_n++;
            ctx->err_type = 5;
            return ND698_FRAME_REJECT;
        }
        ctx->index = 0;
        ctx->rx_phase = ND698_RX_PAYLOAD;
        return ND698_FRAME_HEADER_OK;
    case ND698_RX_PAYLOAD://用户链路数据
        ctx->fcs = nd698_crc16(ctx->fcs, byte);
        if (ctx->min_len > 2048)// 长度大于2048 暂时删除一个字节  为了台体能跑下去。  注意： 还需要超时删除报文！
        {
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_n++;
            ctx->err_type = 6;
            return ND698_FRAME_REJECT;
        }

        if (ctx->index == ctx->min_len - 11 - SA_LEN(ctx->SA))//超过最大长度未测试？？
        {
            ctx->rx_phase = ND698_RX_FCS_LO;
            return ND698_FRAME_NEED_MORE;
        }
        ctx->index++;
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_FCS_LO:
        ctx->fcs = nd698_crc16_finish(ctx->fcs);
        if (byte != (ctx->fcs & 0xff)){
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_n++;
            ctx->err_type = 7;
            return ND698_FRAME_REJECT;
        }
        ctx->rx_phase = ND698_RX_FCS_HI;
        return ND698_FRAME_NEED_MORE;

    case ND698_RX_FCS_HI:
        if (byte != ((ctx->fcs >> 8) & 0xff)){
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_n++;
            ctx->err_type = 8;
            return ND698_FRAME_REJECT;
        }
        ctx->rx_phase = ND698_RX_TAIL;
        return ND698_FRAME_NEED_MORE;
    case ND698_RX_TAIL:
        if (byte != 0x16){
            ctx->rx_phase = ND698_RX_HEADER;
            ctx->err_type = 9;
            return ND698_FRAME_REJECT;
        }
        return ND698_FRAME_FRAME_OK;
    }
    ctx->err_type = 10;
    return ND698_FRAME_REJECT;
}

int nd698_frame_match_byte(void *pctx, uint8_t *b)
{
    switch (nd698_frame_step(pctx, *b))
    {
    case ND698_FRAME_FRAME_OK:
        return 1;
    case ND698_FRAME_REJECT:
        return -1;
    default:
        return 0;
    }
}

static int update_hcs_fcs(void* pctx, uint8_t* byte)
{
    struct context_698_t* ctx = pctx;
    ctx->tx_len++;
    ctx->hcs = nd698_crc16(ctx->hcs, *byte);
    ctx->fcs = nd698_crc16(ctx->fcs, *byte);
    return 0;
}

static int update_fcs(void* pctx, uint8_t* byte)
{
    struct context_698_t* ctx = pctx;
    ctx->tx_len++;
    ctx->fcs = nd698_crc16(ctx->fcs, *byte);
    return 0;
}

static int pack_apdu_byte(void* pctx, uint8_t* byte)
{
    void * pipeline = pctx;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_out_queue(pipeline);
    if (ctx == NULL || fifo == NULL) {
        return 0;
    }
    if (is_scrambler_set(ctx->ctrl)){
        *byte += 0x33;
    }
    append_byte(fifo, *byte, update_fcs, ctx);
    return 0;
}

int fr_pack_698_head(void *, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_out_queue(pipeline);
    if (ctx == NULL) {
        return 0;
    }
    if (fifo == NULL) {
        return 0;
    }
    uint16_t len = mesg->len + SA_LEN(ctx->SA) + 10;
    ctx->hcs = 0xffff;
    ctx->fcs = 0xffff;
    ctx->tx_len = 0;

    for(int i = 0; i < 4; i ++){
        fifoBuf_putByte(fifo, 0xfe);
    }
    fifoBuf_putByte(fifo, 0x68);
    ctx->tx_len++;

    append_byte(fifo, (len & 0xff), update_hcs_fcs, ctx);
    append_byte(fifo, ((len >> 8) & 0xff), update_hcs_fcs, ctx);
    ctx->ctrl |= (1 << 7);//DIR=0表示由服务器发出
    append_byte(fifo, ctx->ctrl, update_hcs_fcs, ctx);
    append_byte(fifo, ctx->SA, update_hcs_fcs, ctx);
    append_data(fifo, ctx->addr, SA_LEN(ctx->SA) + 1, update_hcs_fcs, ctx);
    append_byte(fifo, ctx->CA, update_hcs_fcs, ctx);

    ctx->hcs = nd698_crc16_finish(ctx->hcs);
    append_byte(fifo, (ctx->hcs & 0xff), update_fcs, ctx);
    append_byte(fifo, ((ctx->hcs >> 8) & 0xff), update_fcs, ctx);
    return 1;
}

int fr_pack_698_apdu(void *, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    if (ctx == NULL) {
        return 0;
    }
    fifo_popData(ctx->apdu, mesg->len, pack_apdu_byte, pipeline);
    return 1;
}

int fr_pack_698_tail(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_out_queue(pipeline);
    if (ctx == NULL) {
        return 0;
    }
    if (fifo == NULL) {
        return 0;
    }
    ctx->fcs = nd698_crc16_finish(ctx->fcs);
    fifoBuf_putByte(fifo, ctx->fcs & 0xff);
    ctx->tx_len++;
    fifoBuf_putByte(fifo, ((ctx->fcs >> 8) & 0xff));
    ctx->tx_len++;
    fifoBuf_putByte(fifo, 0x16);
    ctx->tx_len++;
    return 1;
}

uint8_t fr_698_get_logic_name(uint8_t *buf, uint16_t OI)
{
    uint8_t *p=buf;

    *p++ = TYPE_octet_string;
    *p++ = 2;
    *p++ = (uint8_t)(OI >> 8);
    *p++ =  (uint8_t)OI;
    return (p-buf);
}

int fr_rx_698_end(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    fr_pack_698_head(instance, pipeline, mesg);
    if(mesg->len)
        fr_pack_698_apdu(instance, pipeline, mesg);

    fr_pack_698_tail(instance, pipeline, mesg);
    return 0;
}


int fr_timetag_check(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint32_t interval_sec = 0;
    uint32_t time_sec = 0;
    uint32_t time_tag_sec = 0;
    int offset = 0;

    ctx->timeTag_valid = 0;
    if ((ctx->service == LINK_Request) || (ctx->service == SECURITY_Request)){
        return -1;
    }

    switch (ctx->service)
    {
    case CONNECT_Request:
        offset = get_CONNECT_Request_len(instance, pipeline, mesg);
        break;
    case RELEASE_Request:
        offset = 0;
        break;
    case GET_Request:
        offset = get_GET_Request_len(instance, pipeline, mesg);
        break;
    case SET_Request:
    case ACTION_Request:
        offset = get_SET_and_ACTION_Request_len(instance, pipeline, mesg);
        break;
    default:
        return 1;
    }

    if (FRM_LEN_DEFER == offset) {
        return 1; // 交给 handler 拒绝：没有可信的时标位置
    }
    if (offset < 0) {
        return offset;
    }

    memcpy(ctx->timeTag, apdu_rx + ctx->apdu_rx_offset + offset, 11);
    ctx->timeTag_valid = ctx->timeTag[0];
    if (1 == ctx->timeTag_valid) {
        ctx->timeTag_valid = 2;
        if (false == dl_data_time_check(&ctx->timeTag[1], TIME_WILDCARD)){

        }else{
            interval_sec = dl_timeTag_interval(&ctx->timeTag[8], 0);
            time_tag_sec = dl_datetime_to_second(&ctx->timeTag[1], 0);
            time_sec     = rtc_mktime(ctx->time);

            //if((time_tag_sec >= time_sec) &&
               if(((time_tag_sec + interval_sec) > time_sec)){
                ctx->timeTag_valid = 1;
            }
        }
        offset += 11;
    }else{
        ctx->timeTag_valid = 0;
        offset += 1;
    }

    if((ctx->apdu_rx_offset + offset) != ctx->apdu_len_after_decode)
    {
        return -1; //apdu 无法解析
    }

    if(ctx->apdu_len_valid == 0){
        ctx->apdu_len_valid = ctx->apdu_rx_offset + offset;
    }
    return 1;
}

int fr_addr_handle(void * instance, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t i = 0;

    if (2 == get_addr_type(ctx->SA)) {
        return 0;
    }

    //地址判断
    if (0 != SA_LOGIC(ctx->SA)) {
        return 0;
    }

    if(!nd_mb_get_valid(instance)){
        return 0;
    }
    uint8_t tsa[16] = {0};
    nd_mb_get_tsa(instance, tsa, SA_LEN(ctx->SA) + 1);
#if 1
    if(0 == get_addr_type(ctx->SA)){
        if (0 != mem_compare(ctx->addr, tsa, SA_LEN(ctx->SA) + 1)){
            return 0;
        }
    }else if(1 == get_addr_type(ctx->SA)){
        for (i = 0; i < (SA_LEN(ctx->SA) + 1); i++)
        {
            if ((ctx->addr[i] & 0xf0) != 0xa0){
                if ((tsa[i] & 0xf0) != (ctx->addr[i]  & 0xf0)){
                    return 0;
                }
            }
            if ((ctx->addr[i] & 0x0f) != 0x0a){
                if ((tsa[i] & 0x0f) != (ctx->addr[i]  & 0x0f)){
                    return 0;
                }
            }
        }
        memcpy(ctx->addr, tsa, SA_LEN(ctx->SA) + 1);
    }else if(3 == get_addr_type(ctx->SA)){
        if(!((1 == (SA_LEN(ctx->SA) + 1)) && (ctx->addr[0] == 0xaa))){
            return 0;
        }
    }else{
        return 0;
    }
#endif

    return 1;
}

int fr_pack_698_check(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_in_queue(pipeline);
    //struct mbase_control_block_t* ctrl_block = (struct mbase_control_block_t*)nd_pipeline_ctx(pipeline);

    if(!nd_mb_get_valid(instance))
    {
        return -1;
    }

    if (DIR(ctx->ctrl)) {   //合法性和一致性判断
        fifoBuf_removeData(fifo, ctx->min_len + 2);
        return 0;
    }
    //控制域判断
    if ((1 == DIR(ctx->ctrl)) && (1 == PRM(ctx->ctrl))) {
        return 0;
    }

    if (is_cmd(ctx->ctrl)) {
        return 0;
    }

    if(0 == fr_addr_handle(instance, pipeline, mesg)){
        return 0;
    }


    switch(nd_pipeline_id(pipeline))
    {
        case FR_698_PID_IR_RX:
            ctx->channel = FR_698_CHL_IR;
            break;
        case FR_698_PID_RX:
            ctx->channel = FR_698_CHL_RS485_1;
            break;
        case FR_698_PID_PLC_RX:
            ctx->channel = FR_698_CHL_PLC;
            break;
        case FR_698_PID_4852_RX:
            ctx->channel = FR_698_CHL_RS485_2;
            break;
        default:
            ctx->channel = FR_698_CHL_IR;
    }

    if((ctx->channel == FR_698_CHL_IR) || (ctx->channel == FR_698_CHL_RS485_1))
    {
        if(ctx->channel == FR_698_CHL_IR)  nd_mb_set_backlight_tmr(instance, 2* (nd_mb_get_lcd_autodis_list_num(instance)) * (nd_mb_get_lcd_autodis_keep_sec(instance)));
        nd_mb_set_commdisp_ir485(instance, 2);
    }
    else if(ctx->channel == FR_698_CHL_PLC)
    {
        nd_mb_set_commdisp_plc(instance, 2);
    }

    return 1;
}


int fr_apdu_effective_check(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);


    if((3 == get_addr_type(ctx->SA)) &&  (ctx->service != ACTION_Request)){
        return 0;
    }

    if((1 == get_addr_type(ctx->SA)) &&  ((ctx->service == SET_Request) || (ctx->service == ACTION_Request))){
        return 0;
    }
    if (1 == get_addr_type(ctx->SA)) {
        ctx->SA &= 0x3F;
    }

    if(ctx->apdu_len_valid != ctx->apdu_rx_len){
        //ctx->service = ERROR_S_Response;
        //ctx->err_n = 1;
    }
    return 1;
}

int fr_timeTag_optional(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;

    if ((ctx->service == SECURITY_Response) ||
        (ctx->service == ERROR_S_Response)) {
        return 1;
    }
    if(0 == fr_follow_report_optional(instance, pipeline, mesg)){
        if (cache->wr < cache->buf_size) {
            p[cache->wr++] = 0x00;
        }
    }

    if ((ctx->timeTag_valid >= 1) && (cache->wr < cache->buf_size)
        && (apdu_cache_getFree(cache) > 11)){
        memcpy(p+cache->wr, ctx->timeTag, 11);
        cache->wr += 11;
    }else if (cache->wr < cache->buf_size){
        p[cache->wr++] = 0x00;
    }

    return 1;
}

