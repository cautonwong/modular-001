#include <stdbool.h>
#include <string.h>

#include "components/protocol/dl698/fr_report_frames.h"

#include "components/core/ports/meter_base.h"
#include "components/core/types/utils.h"
#include "domain/common/status.h"
#include "report_encoder.h"

/* The 698 adapter keeps the report APDU layout and the bounded encoder. The
 * product port supplies the decoded record package, list items and 2015 mask;
 * this file only lays them out on the wire. */

int nd_report_build_3011(void *instance, struct context_698_t *ctx,
                         uint8_t event_type,
                         const nd_dl698_report_source_t *src)
{
    uint8_t data_buf[500] = {0};
    nd_report_encoder_t encoder;
    uint8_t esam_tail[17] = {0};
    uint8_t data_tag = 1;
    uint8_t end_tag[2] = {0, 0};
    nd_dl698_record_req_t record_req;
    nd_dl698_record_rsp_t record_rsp;
    uint8_t *esam_apdu_p;
    uint16_t apdu_len;
    int ret;

    if ((ctx == NULL) || (src == NULL) || (src->rcsd == NULL)
        || (src->rcsd_n > REQ_RCSD_MAXNUM)) {
        return 0;
    }
    if (nd_report_encoder_init(&encoder, data_buf, sizeof(data_buf)) != 0) {
        return 0;
    }
    if (nd_report_encoder_begin_3011(&encoder,
                                     (uint8_t)nd_mb_get_report_piid(instance),
                                     event_type) != 0) {
        return 0;
    }
    esam_apdu_p = data_buf + encoder.apdu_start;

    if (nd_report_encoder_3011_rcsd(&encoder, &src->rcsd[1],
                                    src->rcsd_n) != 0) {
        return 0;
    }
    if (nd_report_encoder_append(&encoder, &data_tag, 1) != 0) {
        return 0;
    }

    /* The 3011 frame carries one record package: the decoded selector-9 values
     * a client GET would produce, with the legacy 300-byte package capacity. */
    record_req.oad = 0x30110200u;
    record_req.selector = 9;
    record_req.mode = 0;
    record_req.last_no = 1;
    record_req.start_mark = 0;
    record_req.end_mark = 0xffffffffU;
    record_req.interval = 0;
    record_req.interval_special = 0;
    record_req.rcsd = &src->rcsd[1];
    record_req.rcsd_n = src->rcsd_n;
    record_req.out = ctx->apdu_cache + 500;
    record_req.capacity = 300;
    record_rsp.length = 0;
    record_rsp.dar = 0;
    ret = ctx->record_port->read(ctx->record_ctx, &record_req, &record_rsp);
    if (ret < 0) {
        return 0;
    }
    if (nd_report_encoder_append(&encoder, ctx->apdu_cache + 500,
                                 record_rsp.length) != 0) {
        return 0;
    }
    if (nd_report_encoder_append(&encoder, end_tag, sizeof(end_tag)) != 0) {
        return 0;
    }

    apdu_len = (uint16_t)(encoder.offset - encoder.apdu_start);
    if (nd_report_encoder_finish_3011(&encoder) != 0) {
        return 0;
    }

    if (event_type) {
        int esam_abnormal = (nd_mb_get_esam_chip_abnormal(instance)
                             == ND_STATUS_SET);
        uint8_t random_data[12] = {0};

        nd_mb_get_report_random_data(instance, random_data, 12);
        if (!esam_abnormal) {
            get_upreport_esam_rn_mac(instance, esam_apdu_p, apdu_len,
                                     esam_tail);
        }
        if (nd_report_encoder_rn_mac_tail(&encoder,
                                          random_data,
                                          esam_abnormal ? NULL : esam_tail,
                                          esam_abnormal) != 0) {
            return 0;
        }
    }

    ndv_memcopy(ctx->apdu_cache, data_buf, encoder.offset);
    return (int)encoder.offset;
}

int nd_report_build_normal(void *instance, struct context_698_t *ctx,
                           const nd_dl698_report_source_t *src)
{
    uint8_t data_buf[500] = {0};
    uint8_t esam_tail[17] = {0};
    uint8_t *items_buf = ctx->apdu_cache + 500;
    uint8_t num;
    uint8_t i;
    nd_report_encoder_t encoder;
    uint8_t *apdu;
    uint16_t len_apdu;

    if ((ctx == NULL) || (src == NULL)) {
        return 0;
    }
    num = (uint8_t)(src->include_3320 + src->include_2015);
    if (num == 0) {
        return 0;
    }

    for (i = 0; i < src->item_count; i++) {
        uint32_t oad = src->items[i];

        items_buf[(size_t)i * 5u] = TYPE_OAD;
        items_buf[(size_t)i * 5u + 1u] = (uint8_t)(oad >> 24);
        items_buf[(size_t)i * 5u + 2u] = (uint8_t)(oad >> 16);
        items_buf[(size_t)i * 5u + 3u] = (uint8_t)(oad >> 8);
        items_buf[(size_t)i * 5u + 4u] = (uint8_t)oad;
    }

    if (nd_report_encoder_init(&encoder, data_buf, sizeof(data_buf)) != 0) {
        return 0;
    }
    if (nd_report_encoder_begin_normal(&encoder,
                                       (uint8_t)nd_mb_get_report_piid(instance),
                                       num) != 0) {
        return 0;
    }
    if (src->include_3320
        && (nd_report_encoder_3320(&encoder, items_buf,
                                   src->item_count) != 0)) {
        return 0;
    }
    if (src->include_2015
        && (nd_report_encoder_2015(&encoder, src->mask_2015) != 0)) {
        return 0;
    }
    if (nd_report_encoder_end_normal(&encoder) != 0) {
        return 0;
    }

    apdu = data_buf + encoder.apdu_start;
    len_apdu = (uint16_t)(encoder.offset - encoder.apdu_start);

    {
        uint8_t random_data[12] = {0};

        nd_mb_get_report_random_data(instance, random_data, 12);
        if (nd_mb_get_esam_chip_abnormal(instance) == ND_STATUS_SET) {
            if (nd_report_encoder_rn_mac_tail(&encoder, random_data,
                                              NULL, 1) != 0) {
                return 0;
            }
        } else {
            get_upreport_esam_rn_mac(instance, apdu, len_apdu, esam_tail);
            if (nd_report_encoder_rn_mac_tail(&encoder, random_data,
                                              esam_tail, 0) != 0) {
                return 0;
            }
        }
    }

    ndv_memcopy(ctx->apdu_cache, data_buf, encoder.offset);
    return (int)encoder.offset;
}
