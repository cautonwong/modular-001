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

typedef struct {
    uint8_t *buf;
    uint16_t len;
    uint16_t cap;
} esam_stage_t;

enum {
    ESAM_T_COPY = 0x01u,
    ESAM_T_DATA = 0x02u,
    ESAM_T_RN   = 0x04u,
    ESAM_T_ATT  = 0x08u,
    ESAM_T_MAC  = 0x10u,
    ESAM_T_DISP = 0x20u,
};

static __attribute__((noinline)) int esam_stage(esam_stage_t *st,
                                                const uint8_t *src,
                                                uint16_t n)
{
    if (src == NULL) return -1;
    if ((uint32_t)st->len + n > st->cap) return -1;
    memmove(st->buf + st->len, src, n);
    st->len = (uint16_t)(st->len + n);
    return 0;
}

static __attribute__((noinline)) int out_take_mac(esam_out_t *out,
                                                   const uint8_t *buf,
                                                   uint16_t total)
{
    uint16_t n = (uint16_t)(total - 4u);

    out->data_len = n;
    memcpy(out->MAC_data, &buf[n], 4u);
    out->MAC_len = 4u;
    return 0;
}

static int __comm_esam_handle(uint32_t head, esam_data_t *para,
                              uint8_t type, void *esam_hal)
{
    esam_out_t *esam_out = para->output;
    esam_in_t *esam_in = para->input;
    uint16_t len, sw, rx_len, staged_len;
    uint16_t outdata_size = esam_out->data_len;
    esam_stage_t st;
    const uint8_t *att;
    uint16_t att_len;

    if ((type & ESAM_T_DATA) != 0u) esam_in->data_len = 0;
    if ((type & ESAM_T_RN) != 0u) esam_in->RN_Data_len = 0;
    if ((type & ESAM_T_ATT) != 0u) esam_in->AttachData_len = 0;
    if ((type & ESAM_T_MAC) != 0u) esam_in->MAC_len = 0;
    if ((type & ESAM_T_DISP) != 0u) esam_in->Dispersion_factor_len = 0;

    st.buf = esam_in->data_buf;
    st.len = 0;
    st.cap = esam_in->data_buf_len;
    att_len = esam_in->AttachData_len;
    att = (att_len >= 2u) ? esam_in->AttachData : NULL;
    if ((st.buf == NULL) || (st.cap == 0u)) return comm_length_error(para);

    if ((esam_in->Dispersion_factor_len != 0u
         && esam_stage(&st, esam_in->Dispersion_factor,
                       esam_in->Dispersion_factor_len) < 0)
        || (esam_in->RN_Data_len != 0u
            && esam_stage(&st, esam_in->RN_Data,
                          esam_in->RN_Data_len) < 0)) {
        return comm_length_error(para);
    }
    if (att_len > 2u) {
        st.len = 0;
        if (esam_stage(&st, (att != NULL) ? att + 2 : NULL,
                       (uint16_t)(att_len - 2u)) < 0) {
            return comm_length_error(para);
        }
    }
    if ((esam_in->data_len != 0u
         && esam_stage(&st, esam_in->data, esam_in->data_len) < 0)
        || (esam_in->MAC_len != 0u
            && esam_stage(&st, esam_in->MAC_data,
                          esam_in->MAC_len) < 0)) {
        return comm_length_error(para);
    }
    len = st.len;
    staged_len = len;

    if (att_len >= 2u) {
        uint16_t declared = (uint16_t)((att[0] << 8) + att[1]);
        if (declared > len) {
            nd_secure_wipe(st.buf, len);
            return comm_length_error(para);
        }
        len = declared;
    }

    rx_len = len;
    nd_esam_t *esam = board_esam(board_from_hal(esam_hal));
    sw = (uint16_t)nd_esam_transceive(esam, (const uint8_t *)&head,
                                      st.buf, len, st.buf, st.cap, &rx_len);
    len = rx_len;

    if (sw == 0x9000) {
        uint16_t copy_len = (outdata_size == 0) ? len : MIN(outdata_size, len);
        esam_out->data_len = copy_len;
        if ((type & ESAM_T_COPY) != 0u) {
            memcpy(esam_out->data, st.buf, copy_len);
        }
        esam_out->esam_err_no = 0x9000;
        return 0;
    }
    nd_secure_wipe(st.buf, staged_len);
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

    if (((unsigned)request - (unsigned)esam_type_base)
        >= (unsigned)(esam_type_max_cmd - esam_type_base)) {
        return -1;
    }

    void *hal = stategrid_context_board(instance);
    if (request == esam_type_poweron_cmd) {
        return f_esam_698_power_ctrl_on(para, hal);
    }
    if (request == esam_type_poweroff_cmd) {
        ret = f_esam_698_power_ctrl_off(para, hal);
        if ((ret == 0) && (instance != NULL)) {
            stategrid_context_t *context = (stategrid_context_t *)instance;
            if (context->apdu_cache != NULL) {
                nd_secure_wipe(context->apdu_cache, STG_698_APDU_CACHE_SIZE);
            }
        }
        return ret;
    }

    esam_in_t *in = para->input;
    esam_out_t *out = para->output;
    uint32_t head;
    uint8_t type;

    ret = -1;
    switch (request) {
    case esam_type_read_esam_no_cmd: {
        static const uint8_t tx_data[7] = { 0, 5, 0, 0, 0, 0, 0x0D };
        in->data = (uint8_t *)tx_data;
        in->data_len = 7;
        head = 0x01002C80u;
        type = ESAM_T_COPY | ESAM_T_RN | ESAM_T_DISP;
        break;
    }
    case esam_type_read_esam_data_cmd:
        head = in->sid_id;
        type = ESAM_T_COPY | ESAM_T_RN | ESAM_T_MAC | ESAM_T_DISP;
        break;
    case esam_type_meet_consult_cmd:
        head = 0x00000281u | ((in->cmd_type == 1u) ? 1u : 0u);
        in->data_len = 32;
        in->MAC_len = 4;
        type = ESAM_T_RN | ESAM_T_ATT | ESAM_T_DISP;
        break;
    case esam_type_get_esam_p2_info_cmd:
        head = 0x00003680u | ((uint32_t)in->cmd_type << 24);
        type = ESAM_T_COPY | ESAM_T_DATA | ESAM_T_RN | ESAM_T_ATT
               | ESAM_T_MAC | ESAM_T_DISP;
        break;
    case esam_type_rn_mac_cmd: {
        static const uint8_t head1[4] = { 0x00, 0x0E, 0x0A, 0x10 };
        if ((in->cmd_type < 1u) || (in->cmd_type > 3u)) goto done;
        head = 0x02400080u | ((uint32_t)head1[in->cmd_type] << 8);
        type = ESAM_T_ATT | ESAM_T_MAC | ESAM_T_DISP;
        break;
    }
    case esam_type_ver_sid_mac_cmd:
    case esam_type_write_cmd:
        head = __builtin_bswap32(in->sid_id);
        type = ESAM_T_COPY | ESAM_T_RN | ESAM_T_DISP;
        break;
    case esam_type_sid_mac_cmd: {
        uint8_t cmd = in->cmd_type;
        uint8_t *buf = in->data_buf;
        if (in->from_type == 1u) {
            if ((cmd < 1u) || (cmd > 3u)) goto done;
            head = 0x2482u | ((uint32_t)(uint8_t)(0x10u + cmd) << 24);
            if (cmd != 2u) {
                uint16_t apdu_len = in->data_len;
                uint8_t *src = in->data;
                if ((buf == NULL) || (src == NULL)
                    || ((uint32_t)apdu_len + 6u > in->data_buf_len)) {
                    goto done;
                }
                memcpy(buf, src, apdu_len);
                uint16_t header_len = (cmd == 1u)
                    ? (uint16_t)(apdu_len + 4u)
                    : (uint16_t)((((uint32_t)apdu_len + 18u) & ~15u) + 4u);
                uint8_t *p = buf + apdu_len;
                p[0] = 0x80; p[1] = 0x24;
                p[2] = (uint8_t)(0x10u + cmd); p[3] = 0x00;
                p[4] = (uint8_t)(header_len >> 8);
                p[5] = (uint8_t)header_len;
                in->data = buf;
                in->data_len = (uint16_t)(apdu_len + 6u);
            }
        } else {
            uint8_t h3;
            if ((cmd < 1u) || (cmd > 3u)) goto done;
            h3 = (cmd == 1u) ? 0x11u
                             : (uint8_t)((cmd == 2u) ? 0xA6u : 0xA7u);
            head = 0x00001C81u | ((uint32_t)h3 << 24);
        }
        type = ESAM_T_RN | ESAM_T_ATT | ESAM_T_MAC | ESAM_T_DISP;
        break;
    }
    case esam_type_softwarecheck_cmd:
        if ((uint8_t)(in->cmd_type - 9u) > 4u) goto done;
        head = 0x00480A80u | ((uint32_t)in->cmd_type << 24);
        type = ESAM_T_COPY | ESAM_T_ATT | ESAM_T_MAC;
        break;
    case esam_type_upreport_cmd:
        head = 0x03011480u;
        type = ESAM_T_DISP | ESAM_T_RN | ESAM_T_ATT | ESAM_T_MAC;
        break;
    case esam_type_upreportcheck_cmd:
        head = 0x81400E80u;
        type = ESAM_T_DISP | ESAM_T_ATT;
        break;
    default:
        return -1;
    }

    ret = __comm_esam_handle(head, para, type, hal);
    if (ret == 0) {
        switch (request) {
        case esam_type_meet_consult_cmd: {
            uint16_t n = (in->cmd_type == 1u) ? 64u : 48u;
            if (out->data_len < (uint16_t)(n + 4u)) {
                ret = -1;
                break;
            }
            memcpy(out->data, in->data_buf, n);
            ret = out_take_mac(out, in->data_buf, (uint16_t)(n + 4u));
            break;
        }
        case esam_type_rn_mac_cmd: {
            uint8_t cmd = in->cmd_type;
            uint16_t n = out->data_len;
            uint8_t *buf = in->data_buf;
            if (cmd == 1u) {
                if (n < 4u) {
                    ret = -1;
                } else {
                    memcpy(out->MAC_data, buf, 4u);
                    out->MAC_len = 4u;
                }
            } else if (cmd == 2u) {
                memcpy(out->data, buf, n);
            } else if (n < 4u) {
                ret = -1;
            } else {
                memcpy(out->data, buf, (uint16_t)(n - 4u));
                ret = out_take_mac(out, buf, n);
            }
            break;
        }
        case esam_type_sid_mac_cmd: {
            uint8_t cmd = in->cmd_type;
            uint16_t n = out->data_len;
            uint8_t *buf = in->data_buf;
            if ((cmd != 2u) && (n < 4u)) {
                ret = -1;
                break;
            }
            memcpy(out->data, buf, n);
            if (cmd == 2u) {
                out->MAC_len = 0;
            } else {
                ret = out_take_mac(out, buf, n);
            }
            break;
        }
        case esam_type_upreport_cmd:
            out->data_len = 16u;
            memcpy(out->data, in->data_buf, 16u);
            break;
        default:
            break;
        }
    }
done:
    if ((ret < 0) && (out->esam_err_no != 0)) {
        mac_err_cnt_add(instance);
    }
    return ret;
}
