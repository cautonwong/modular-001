#include "components/core/types/type_def.h"
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#include <string.h>
#include "components/core/utils/utils.h"
#include "domains/common/secure_wipe.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "targets/metering/stategrid_single/board/board_esam.h"
#include "targets/metering/stategrid_single/board/meter_status.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "fr_698_esam.h"
#include "components/security/esam/io_type.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "targets/metering/stategrid_single/security/esam_pro.h"

typedef struct esam_698_input_t esam_in_t;
typedef struct esam_698_output_t esam_out_t;
typedef struct esam_698_data_t esam_data_t;

enum verification_choice_e
{
   verification_choice_SID_MAC,
   verification_choice_RN,
   verification_choice_RN_MAC,
   verification_choice_SID,
};

static stategrid_board_state_t *board_from_hal(void *esam_hal)
{
    return (stategrid_board_state_t *)esam_hal;
}

static int comm_length_error(esam_data_t *para)
{
    esam_in_t *esam_in = para->input;

    if (esam_in != NULL) {
        uint8_t *buf = esam_in->data_buf;
        uint16_t n = esam_in->data_buf_len;
        if ((buf != NULL) && (n != 0u)) nd_secure_wipe(buf, n);
    }
    para->output->esam_err_no = 0x6700;
    return -1;
}

static int esam_stage_field(uint8_t *buf, uint16_t *len,
                            uint16_t capacity, const uint8_t *src,
                            uint16_t n, int overwrite)
{
    uint16_t at = overwrite ? 0u : *len;

    if (overwrite) {
        if (n > capacity) return -1;
    } else if ((uint32_t)at + n > capacity) {
        return -1;
    }
    memmove(buf + at, src, n);
    *len = (uint16_t)(at + n);
    return 0;
}

static int __comm_esam_handle(uint32_t head, esam_data_t *para,
                              uint8_t type, void *esam_hal)
{
    esam_out_t *esam_out = para->output;
    esam_in_t *esam_in = para->input;
    uint16_t len = 0, sw, rx_len, staged_len;
    uint16_t outdata_size = esam_out->data_len;
    uint16_t capacity = esam_in->data_buf_len;
    uint8_t *buf = esam_in->data_buf;
    const uint8_t *att = esam_in->AttachData;
    uint16_t att_len = esam_in->AttachData_len;

    if ((buf == NULL) || (capacity == 0u)) return comm_length_error(para);

    const struct {
        const uint8_t *p;
        uint16_t n;
        uint8_t ow;
    } f[5] = {
        { esam_in->Dispersion_factor, esam_in->Dispersion_factor_len, 1u },
        { esam_in->RN_Data, esam_in->RN_Data_len, 0u },
        { (att_len > 2u) ? ((att != NULL) ? att + 2 : NULL) : NULL,
          (uint16_t)((att_len > 2u) ? (att_len - 2u) : 0u), 1u },
        { esam_in->data, esam_in->data_len, 0u },
        { esam_in->MAC_data, (uint16_t)esam_in->MAC_len, 0u },
    };
    for (uint8_t i = 0; i < 5u; i++) {
        if (f[i].n == 0u) continue;
        if (f[i].p == NULL) return comm_length_error(para);
        if (esam_stage_field(buf, &len, capacity, f[i].p, f[i].n, f[i].ow) < 0) {
            return comm_length_error(para);
        }
    }

    staged_len = len;
    if (att_len >= 2u) {
        uint16_t declared = (uint16_t)((att[0] << 8) + att[1]);
        if (declared > len) {
            nd_secure_wipe(buf, len);
            return comm_length_error(para);
        }
        len = declared;
    }

    rx_len = len;
    nd_esam_t *esam = board_esam(board_from_hal(esam_hal));
    sw = (uint16_t)nd_esam_transceive(esam, (const uint8_t *)&head,
                                      buf, len, buf, capacity, &rx_len);
    len = rx_len;

    if (sw == 0x9000) {
        uint16_t copy_len = (outdata_size == 0) ? len : MIN(outdata_size, len);
        esam_out->data_len = copy_len;
        if (type) memcpy(esam_out->data, buf, copy_len);
        esam_out->esam_err_no = 0x9000;
        return 0;
    }
    nd_secure_wipe(buf, staged_len);
    esam_out->esam_chip_abnormal =
        nd_esam_link_ok(esam) ? ND_WIRE_STATUS_RESET : ND_WIRE_STATUS_SET;
    esam_out->esam_err_no = sw;
    return -1;
}

static int f_esam_698_power_ctrl_on(esam_data_t *para, void *esam_hal)
{
    (void)para;
    return nd_esam_power_on(board_esam(board_from_hal(esam_hal)));
}

static int f_esam_698_power_ctrl_off(esam_data_t *para, void *esam_hal)
{
    (void)para;
    return nd_esam_power_off(board_esam(board_from_hal(esam_hal)));
}

static int f_esam_type_read_esam_no(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;
    static const uint8_t tx_data[7] = { 0, 5, 0, 0, 0, 0, 0x0D };

    esam_in->RN_Data_len = 0;
    esam_in->data_len = 7;
    esam_in->Dispersion_factor_len = 0;
    esam_in->data = (uint8_t *)tx_data;
    return __comm_esam_handle(0x01002C80u, para, 7, esam_hal);
}

static int f_esam_type_read_esam_data(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;

    esam_in->RN_Data_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;
    return __comm_esam_handle(esam_in->sid_id, para, 1, esam_hal);
}

static int f_esam_type_meet_consult(esam_data_t *para, void *esam_hal)
{
    esam_out_t *esam_out = para->output;
    esam_in_t *esam_in = para->input;
    uint8_t cmd = esam_in->cmd_type;
    uint32_t head = 0x00000281u | ((cmd == 1u) ? 1u : 0u);

    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->data_len = 32;
    esam_in->MAC_len = 4;
    esam_in->Dispersion_factor_len = 0;

    if (__comm_esam_handle(head, para, 0, esam_hal) != 0) return -1;
    uint16_t n = (cmd == 1) ? 64 : 48;
    uint8_t *buf = esam_in->data_buf;
    if (esam_out->data_len < (uint16_t)(n + 4u)) {
        return -1;
    }
    esam_out->data_len = n;
    memcpy(esam_out->data, buf, n);
    esam_out->MAC_len = 4;
    memcpy(esam_out->MAC_data, buf + n, 4);
    return 0;
}

static int f_esam_type_get_esam_p2_info2(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;
    uint32_t head = 0x00003680u | ((uint32_t)esam_in->cmd_type << 24);

    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->data_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;
    return __comm_esam_handle(head, para, 1, esam_hal);
}

static int f_esam_type_ver_rn_mac(esam_data_t *para, void *esam_hal)
{
    esam_out_t *esam_out = para->output;
    esam_in_t *esam_in = para->input;
    uint8_t cmd = esam_in->cmd_type;

    if ((cmd < 1u) || (cmd > 3u)) return -1;
    static const uint8_t head1[4] = {0x00, 0x0E, 0x0A, 0x10};
    uint32_t head = 0x02400080u | ((uint32_t)head1[cmd] << 8);
    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;

    if (__comm_esam_handle(head, para, 0, esam_hal) != 0) return -1;
    uint16_t n = esam_out->data_len;
    uint8_t *buf = esam_in->data_buf;
    if (cmd == 1u) {
        if (n < 4u) return -1;
        memcpy(esam_out->MAC_data, buf, 4);
        esam_out->MAC_len = 4;
    } else if (cmd == 2u) {
        memcpy(esam_out->data, buf, n);
    } else {
        if (n < 4u) return -1;
        n = (uint16_t)(n - 4u);
        esam_out->data_len = n;
        memcpy(esam_out->data, buf, n);
        memcpy(esam_out->MAC_data, &buf[n], 4);
        esam_out->MAC_len = 4;
    }
    return 0;
}

static int f_esam_type_sid_mac(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;
    esam_out_t *esam_out = para->output;
    uint8_t cmd = esam_in->cmd_type;
    uint8_t *buf = esam_in->data_buf;
    uint32_t head;

    if (esam_in->from_type == 1u) {
        if ((cmd < 1u) || (cmd > 3u)) return -1;
        head = 0x2482u | ((uint32_t)(uint8_t)(0x10u + cmd) << 24);
        if (cmd != 2u) {
            uint16_t apdu_len = esam_in->data_len;
            uint8_t *src = esam_in->data;
            if ((buf == NULL) || (src == NULL)
                || ((uint32_t)apdu_len + 6u > esam_in->data_buf_len)) {
                return -1;
            }
            memcpy(buf, src, apdu_len);
            uint16_t header_len = (cmd == 1u)
                ? (uint16_t)(apdu_len + 4u)
                : (uint16_t)((((uint32_t)apdu_len + 18u) & ~15u) + 4u);
            uint8_t *p = buf + apdu_len;
            p[0] = 0x80; p[1] = 0x24; p[2] = (uint8_t)(0x10u + cmd); p[3] = 0x00;
            p[4] = (uint8_t)(header_len >> 8);
            p[5] = (uint8_t)header_len;
            esam_in->data = buf;
            esam_in->data_len = (uint16_t)(apdu_len + 6u);
        }
    } else {
        if ((cmd < 1u) || (cmd > 3u)) return -1;
        uint8_t h3 = (cmd == 1u) ? 0x11u
                                 : (uint8_t)((cmd == 2u) ? 0xA6u : 0xA7u);
        head = 0x00001C81u | ((uint32_t)h3 << 24);
    }
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;

    if (__comm_esam_handle(head, para, 0, esam_hal) != 0) return -1;
    uint16_t n = esam_out->data_len;
    buf = esam_in->data_buf;
    if ((cmd != 2u) && (n < 4u)) return -1;
    memcpy(esam_out->data, buf, n);
    if (cmd == 2u) {
        esam_out->MAC_len = 0;
        return 0;
    }
    esam_out->MAC_len = 4;
    n = (uint16_t)(n - 4u);
    esam_out->data_len = n;
    memcpy(esam_out->MAC_data, &buf[n], 4);
    return 0;
}

static int f_esam_type_write(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;
    uint32_t sid = esam_in->sid_id;
    uint32_t head = ((sid & 0x000000FFu) << 24)
                  | ((sid & 0x0000FF00u) << 8)
                  | ((sid & 0x00FF0000u) >> 8)
                  | ((sid & 0xFF000000u) >> 24);

    esam_in->RN_Data_len = 0;
    esam_in->Dispersion_factor_len = 0;
    return __comm_esam_handle(head, para, 1, esam_hal);
}

static int f_esam_type_software_check(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;
    uint8_t cmd = esam_in->cmd_type;

    if ((cmd <= 0x08u) || (cmd >= 0x0Eu)) return -1;
    uint32_t head = 0x00480A80u | ((uint32_t)cmd << 24);
    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    return __comm_esam_handle(head, para, 1, esam_hal);
}

static int f_esam_type_upreport(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;
    esam_out_t *esam_out = para->output;
    static const uint32_t head = 0x03011480u;

    esam_in->Dispersion_factor_len = 0;
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    if (__comm_esam_handle(head, para, 0, esam_hal) != 0) return -1;
    esam_out->data_len = 16;
    memcpy(esam_out->data, esam_in->data_buf, 16);
    return 0;
}

static int f_esam_type_upreport_check(esam_data_t *para, void *esam_hal)
{
    esam_in_t *esam_in = para->input;
    esam_in->Dispersion_factor_len = 0;
    esam_in->AttachData_len = 0;
    return __comm_esam_handle(0x81400E80u, para, 0, esam_hal);
}

int esam_pro_handle(void *instance, int fd, int request, void *param)
{
    esam_data_t *para = (esam_data_t *)param;
    int ret = 0;

    (void)fd;

    if (nd_meter_status_esam_power(instance) == 0)
    {
        ret = f_esam_698_power_ctrl_on(para, stategrid_context_board(instance));
        nd_meter_status_esam_power_set(instance, 1, 10);
        if (ret < 0)
        {
            return ret;
        }
    }

    if ((request < esam_type_max_cmd) && (request >= esam_type_base))
    {
        void *hal = stategrid_context_board(instance);
        switch (request) {
        case esam_type_poweron_cmd: ret = f_esam_698_power_ctrl_on(para, hal); break;
        case esam_type_poweroff_cmd: ret = f_esam_698_power_ctrl_off(para, hal); break;
        case esam_type_read_esam_no_cmd: ret = f_esam_type_read_esam_no(para, hal); break;
        case esam_type_read_esam_data_cmd: ret = f_esam_type_read_esam_data(para, hal); break;
        case esam_type_meet_consult_cmd: ret = f_esam_type_meet_consult(para, hal); break;
        case esam_type_get_esam_p2_info_cmd: ret = f_esam_type_get_esam_p2_info2(para, hal); break;
        case esam_type_rn_mac_cmd: ret = f_esam_type_ver_rn_mac(para, hal); break;
        case esam_type_ver_sid_mac_cmd:
        case esam_type_write_cmd: ret = f_esam_type_write(para, hal); break;
        case esam_type_sid_mac_cmd: ret = f_esam_type_sid_mac(para, hal); break;
        case esam_type_softwarecheck_cmd: ret = f_esam_type_software_check(para, hal); break;
        case esam_type_upreport_cmd: ret = f_esam_type_upreport(para, hal); break;
        case esam_type_upreportcheck_cmd: ret = f_esam_type_upreport_check(para, hal); break;
        default: return -1;
        }

        if (request == esam_type_poweroff_cmd) {
            stategrid_context_t *context = (stategrid_context_t *)instance;
            if ((ret == 0) && (context != NULL)
                && (context->apdu_cache != NULL)) {
                nd_secure_wipe(context->apdu_cache, STG_698_APDU_CACHE_SIZE);
            }
        } else if ((request != esam_type_poweron_cmd) && (ret < 0)) {
            esam_out_t *out = (esam_out_t *)para->output;
            if (out->esam_err_no) {
                mac_err_cnt_add(instance);
            }
        }
        return ret;
    }
    return -1;
}
