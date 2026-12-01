#include <stdbool.h>
#include "components/protocol/dl698/fr_report_frames.h"

#include "parameter_port.h"
#include "report_list.h"
#include "components/core/ports/meter_base.h"
#include "domain/common/status.h"
#include "components/protocol/dl698/report_policy.h"
#include "components/protocol/dl698/report_retry.h"
#include "report_encoder.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"
#include <string.h>

int active_report_3011_pro(void * instance, void * pipeline, nd_dl698_msg_t* mesg, uint8_t eventtype)
{
    struct context_698_t *ctx = (struct context_698_t *)nd_pipeline_ctx(pipeline);
    uint8_t data_buf[500] = {0};
    nd_report_encoder_t encoder;
    uint32_t rcsd_list[(REQ_RCSD_MAXNUM + 1)];
    uint32_t oad;
    uint16_t data_len = 0;
    uint16_t apdu_len = 0;
    uint8_t *esam_apdu_p;
    uint8_t esam_tail[17] = {0};
    uint8_t data_tag = 1;
    uint8_t end_tag[2] = {0, 0};
    uint8_t record_input[2 + REQ_RCSD_MAXNUM * 5];
    uint16_t record_input_len = 0;
    uint16_t capacity;
    uint16_t i;
    nd_dl698_record_req_t record_req;
    nd_dl698_record_rsp_t record_rsp;
    int ret;

    if (false == active_report_enable_check(instance, pipeline, mesg))
    {
        return 0;
    }

    if (false == report_channel_check(instance, FR_698_CHL_PLC, ctx))
    {
        return 0;
    }

    if (false == active_report_check_3011(instance, pipeline, mesg,
                                          ctx->apdu_cache + 500,
                                          eventtype))
    {
        return 0;
    }

    if (nd_report_encoder_init(&encoder, data_buf, sizeof(data_buf)) != 0)
    {
        return 0;
    }
    if (nd_report_encoder_begin_3011(&encoder, nd_mb_get_report_piid(instance),
                                     eventtype) != 0)
    {
        return 0;
    }
    esam_apdu_p = data_buf + encoder.apdu_start;

    oad = 0x30110200;
    get_capture_list(instance, oad, rcsd_list, 3);
    if (rcsd_list[0] > REQ_RCSD_MAXNUM)
    {
        return -1;
    }
    if (nd_report_encoder_3011_rcsd(&encoder, &rcsd_list[1],
                                    (uint8_t)rcsd_list[0]) != 0)
    {
        return 0;
    }
    if (nd_report_encoder_append(&encoder, &data_tag, 1) != 0)
    {
        return 0;
    }

    /* The 3011 frame carries one record package. Feed the record port the
     * selector-9 payload and RCSD it would have parsed from a GET request;
     * the package-only selector writes just the package bytes. */
    record_input[record_input_len++] = 0x01; /* last_no */
    record_input[record_input_len++] = (uint8_t)rcsd_list[0];
    for (i = 0; i < rcsd_list[0]; i++)
    {
        record_input[record_input_len++] = 0x00;
        uint32_to_buf_msb(rcsd_list[1 + i], &record_input[record_input_len]);
        record_input_len = (uint16_t)(record_input_len + 4);
    }
    capacity = 300;
    capacity = (uint16_t)(capacity + 3); /* undo the package count reserve */
    if ((ctx->security_choice == SECURITY_CHOICE_0_Plaintext)
        || (ctx->security_choice == SECURITY_CHOICE_1_Ciphertext))
    {
        capacity = (uint16_t)(capacity + Reserved_EsamENCode_Len);
    }
    record_req.oad = oad;
    record_req.selector = ND_DL698_RECORD_SELECT_PACKAGE;
    record_req.pipeline = pipeline;
    record_req.input = record_input;
    record_req.input_len = record_input_len;
    record_req.out = ctx->apdu_cache + 500;
    record_req.capacity = capacity;
    record_rsp.length = 0;
    record_rsp.consumed = 0;
    record_rsp.dar = 0;
    ret = ctx->record_port->read(ctx->record_ctx, &record_req, &record_rsp);
    if (ret < 0)
    {
        return 0;
    }
    data_len = record_rsp.length;
    if (nd_report_encoder_append(&encoder,
                                 ctx->apdu_cache + 500,
                                 data_len) != 0)
    {
        return 0;
    }
    if (nd_report_encoder_append(&encoder, end_tag, sizeof(end_tag)) != 0)
    {
        return 0;
    }

    apdu_len = encoder.offset - encoder.apdu_start;
    if (nd_report_encoder_finish_3011(&encoder) != 0)
    {
        return 0;
    }

    if (eventtype)
    {
        int esam_abnormal = (nd_mb_get_esam_chip_abnormal(instance)
                             == ND_STATUS_SET);
        uint8_t random_data[12] = {0};

        nd_mb_get_report_random_data(instance, random_data, 12);
        if (!esam_abnormal)
        {
            get_upreport_esam_rn_mac(instance, esam_apdu_p, apdu_len,
                                     esam_tail);
        }
        if (nd_report_encoder_rn_mac_tail(&encoder,
                                          random_data,
                                          esam_abnormal ? NULL : esam_tail,
                                          esam_abnormal) != 0)
        {
            return 0;
        }
    }

    ndv_memcopy(ctx->apdu_cache, data_buf, encoder.offset);
    return (int)encoder.offset;
}

//函数返回值为主动上报oad个数，    传入buf空间需保证300字节 
uint8_t active_report_3320list_get(void * instance, void *pipeline, nd_dl698_msg_t*, uint8_t* buf)
{
    struct context_698_t *ctx = (struct context_698_t *)nd_pipeline_ctx(pipeline);
    nd_report_list_t list;
    uint8_t tmp_buf[241];
    uint8_t i, count = 0, rptmode;
    uint8_t *p = buf;

    if (dl698_parameter_read(ctx->parameter,
                             DL698_PARAM_REPORT_3320_LIST_PLC, tmp_buf,
                             sizeof(tmp_buf)) != 0)
    {
        return 0;
    }
    if (nd_report_list_parse(&list, tmp_buf, sizeof(tmp_buf)) != 0)
    {
        return 0;
    }

    for (i = 0; i < list.count; i++)
    {
        rptmode = read_event_report_flag_mode(instance, list.oad[i], 1);
        if ((rptmode == FOLLOW_RPT) || (list.oad[i] == 0x30110200))
        {
            continue;
        }

        *p++ = TYPE_OAD;
        mem_swap_cpy(p, &tmp_buf[1 + (size_t)i * 4], 4);
        p += 4;
        count++;
    }
    return count;
}
//2015跟随上报状态字  检查是否需要上报，及获取状态字
//mode: 0 主动上报， 1跟随上报
uint32_t report_2015_get(void * instance, void *, nd_dl698_msg_t*, uint16_t chn, enum report_mode_t mode)
{
    uint32_t value;

    uint8_t rptmode = 0;

    rptmode = read_event_report_flag_mode(instance, 0x20150200, 1);

    if (rptmode != mode)
    {
        return 0;
    }

    value = nd_mb_get_report_2015_state(instance, chn%4);  //FR_698_CHL_PLC

    return value;
}
// get_data:0 只判断是否需要上报。  其他:获取一次上报内容
int active_report_normal_pro(void * instance, void * pipeline, nd_dl698_msg_t* mesg, uint8_t get_data, nd_report_retry_t* retry)
{
    struct context_698_t *ctx = (struct context_698_t *)nd_pipeline_ctx(pipeline);
    uint8_t* apdu, num, count = 0;
    uint32_t value = 0;
    uint16_t len_apdu = 0;
    int include_3320 = 0, include_2015 = 0;
    uint8_t data_buf[500] = {0};
    uint8_t esam_tail[17] = {0};
    uint8_t* tmp_buff = ctx->apdu_cache + 500;

    if (false == active_report_enable_check(instance, pipeline, mesg))
    {
        return 0;
    }

    if (false == report_channel_check(instance, FR_698_CHL_PLC, ctx))
    {
        return 0;
    }


    num = 0;

    if (retry->cmdtype & ND_REPORT_CMD_3320)
    {
        count = active_report_3320list_get(instance, pipeline, mesg, &tmp_buff[0]);
    }
    if (retry->cmdtype & ND_REPORT_CMD_2015)
    {
        value = report_2015_get(instance, pipeline, mesg, FR_698_CHL_PLC, ACTIVE_RPT);
    }

    nd_report_retry_normal_prepare(retry, get_data, count != 0, value != 0,
                                   &include_3320, &include_2015);

    if (!include_3320 && !include_2015)
    {
        return 0;
    }

    if (include_3320)
    {
        num++;
    }
    if (include_2015)
    {
        num++;
    }

    if (num == 0)
    {
        return 0;
    }
    nd_report_encoder_t encoder;

    if (nd_report_encoder_init(&encoder, data_buf, sizeof(data_buf)) != 0)
    {
        return 0;
    }
    if (nd_report_encoder_begin_normal(&encoder,
                                       nd_mb_get_report_piid(instance), num) != 0)
    {
        return 0;
    }
    if (include_3320
        && (nd_report_encoder_3320(&encoder, &tmp_buff[0], count) != 0))
    {
        return 0;
    }
    if (include_2015
        && (nd_report_encoder_2015(&encoder, value) != 0))
    {
        return 0;
    }
    if (nd_report_encoder_end_normal(&encoder) != 0)
    {
        return 0;
    }

    apdu = data_buf + encoder.apdu_start;
    len_apdu = (uint16_t)(encoder.offset - encoder.apdu_start);

    uint8_t random_data[12] = {0};

    nd_mb_get_report_random_data(instance, random_data, 12);
    if (nd_mb_get_esam_chip_abnormal(instance) == ND_STATUS_SET)
    {
        if (nd_report_encoder_rn_mac_tail(&encoder,
                                          random_data,
                                          NULL, 1) != 0)
        {
            return 0;
        }
    }
    else
    {
        get_upreport_esam_rn_mac(instance, apdu, len_apdu, esam_tail);
        if (nd_report_encoder_rn_mac_tail(&encoder,
                                          random_data,
                                          esam_tail, 0) != 0)
        {
            return 0;
        }
    }

    ndv_memcopy(ctx->apdu_cache, data_buf, encoder.offset);

    return (int)encoder.offset;
}

