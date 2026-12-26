#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dl645/nd645_types.h"
#include "targets/metering/stategrid_single/protocol645/ctl_03_SafeAuthen.h"

#include "components/core/types/nd_span.h"

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/nd698_types.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol645/645id_table.h"
#include "targets/metering/stategrid_single/protocol645/dl645_policy.h"

#define PARAM_BASE ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter << 16))

static void swap_blocks(uint8_t *p, uint8_t count, uint8_t width)
{
    for (uint8_t i = 0; i < count; i++) swap_buffer(p + width * i, width);
}

static void step_fee_swap(uint8_t *p, uint8_t len)
{
    if (len < 18u) return;
    uint8_t groups = (uint8_t)((len - 18u) / 4u);
    swap_blocks(p, groups, 4);
    for (uint8_t i = 0; i < 6; i++) swap_buffer(p + 4 * groups + 3 * i, 3);
}

static void decrypt_data_swap(uint8_t *p, uint8_t len, uint32_t id)
{
    if (len > 4) {
        ndv_memcopy(p, p + 4, (uint16_t)(len - 4));
        len = (uint8_t)(len - 4);
    }
    if ((id >> 24) != 0x04u) {
        swap_buffer(p, len);
        return;
    }
    uint8_t b1 = (uint8_t)((id >> 16) & 0xFFu);
    uint8_t b2 = (uint8_t)((id >> 8) & 0xFFu);
    if (id == 0x0400040Fu) {
        swap_blocks(p, 2, 4);
        swap_buffer(p + 8, 3);
    } else if (b1 == 0x01u || b1 == 0x02u || b1 == 0x07u) {
        swap_blocks(p, (uint8_t)(len / 3), 3);
    } else if (b1 == 0x05u) {
        swap_blocks(p, (uint8_t)(len / 4), 4);
    } else if (b1 == 0x06u) {
        step_fee_swap(p, len);
    } else if (b1 == 0x04u && (b2 == 0x01u || b2 == 0x02u)) {
        swap_buffer(p, 4);
    } else {
        swap_buffer(p, len);
    }
}

int8_t security_decode_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                           uint8_t *tx_len, struct context_645_t *ctx)
{
    uint8_t buf[160] = { 0 };
    uint32_t esam_addr;
    uint16_t apdu_len = ctx->apdu_rx_len;
    uint8_t ctrl = ctx->ctrl; struct mbase_control_block_t *m = nd_mb_mbase(instance);
    (void)p_tx; (void)tx_len;

    if (nd_mbase_auth_timeout_645(m) == 0) return RS_ERR_PASS;
    switch (ctrl) {
    case 0x1c: esam_addr = 0x8012C082; break;
    case 0x14: esam_addr = 0x8012C083; break;
    case 0x1A: esam_addr = 0x8012C084; break;
    case 0x19:
    case 0x1b: esam_addr = 0x8012C085; break;
    default: return -RS_ERR_OTHERS;
    }
    uint8_t *apdu = p_rx;
    uint32_t di = 0;
    uint16_t hdr = 8;
    if (ctrl == 0x14) {
        if (apdu_len < 16) return -RS_ERR_OTHERS;
        memcpy(&di, apdu, 4);
        apdu += 4; hdr = 12;
    } else if (apdu_len < 8) {
        return -RS_ERR_OTHERS;
    }
    apdu += 4;
    memcpy(nd_mbase_handler_code(m), apdu, 4);
    apdu += 4;
    uint16_t tail = (ctrl == 0x14) ? 4u : 0u;
    uint16_t payload_len = (uint16_t)(apdu_len - hdr - tail);
    nd_wslice_t out = nd_wslice_make(buf, (uint16_t)sizeof(buf));
    if (nd_wslice_reserve(&out, (uint16_t)(payload_len + tail)) != 0) return -RS_ERR_OTHERS;
    mem_swap_cpy(buf, apdu, payload_len);

    if (tail) {
        apdu += payload_len;
        mem_swap_cpy(buf + payload_len, apdu, 4);
        payload_len = (uint16_t)(payload_len + 4);
    }
    int ret = write_esam(instance, esam_addr, buf, payload_len);
    if (ret < 0) return -SC_ERR_ESAM;
    if (ret > (int)sizeof(buf)) return -RS_ERR_OTHERS;
    uint8_t decode_len = (uint8_t)ret;
    if (ctrl == 0x1b) {
        mem_swap_cpy(&p_rx[8], buf, decode_len);
        swap_buffer(&p_rx[12], 8);
    } else if (ctrl == 0x14) {
        if (decode_len < 1 || (uint8_t)(buf[0] + 1) != decode_len)
            return -RS_ERR_OTHERS;
        decode_len--;
        decrypt_data_swap(&buf[1], decode_len, di);
        ndv_memcopy(&p_rx[12], &buf[1], decode_len);
    } else {
        ndv_memcopy(&p_rx[8], buf, decode_len);
    }
    ctx->apdu_rx_len = (uint16_t)(8 + decode_len);
    *(p_rx - 1) = (uint8_t)ctx->apdu_rx_len;
    return 1;
}

int8_t security_judge_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                          uint8_t *tx_len, struct context_645_t *ctx)
{
    int8_t err;
    uint32_t di = 0;
    uint8_t ctrl = ctx->ctrl;
    uint8_t p0 = ctx->password[0];
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (p0 == DL645_PA_PLAIN_02 || p0 == DL645_PA_PLAIN_04) {
        if (nd645_cmp_password(instance, ctx->password) == 0) {
            if (ctrl == 0x14) memcpy(&di, p_rx, 4);
            err = ((nd_mbase_metertype(m) & F_Password_En)
                   || ctrl == 0x1B || ctrl == 0x1C
                   || di == 0x04001503u) ? 1 : 0;
        } else {
            err = -RS_ERR_PASS;
        }
    } else if (p0 == DL645_PA_SC_CIPHER) {
        if (nd_mbase_mac_suspend_state(m) == true)
            err = -RS_ERR_OTHERS;
        else
            err = security_decode_645(instance, p_rx, p_tx, tx_len, ctx);
    } else {
        err = -RS_ERR_OTHERS;
    }
    if (nd_mbase_factor_mode(m) == true) err = 1;
    return err;
}

static int dl645_remote_authenticate(void *instance,
                                     struct mbase_control_block_t *m,
                                     uint8_t *p_rx, uint8_t *p_tx,
                                     uint8_t *tx_len,
                                     struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *apdu = p_rx, *p_tx_cache = p_tx;
    uint8_t buf[64] = { 0 };
    uint32_t auth_tmr;
    int ret;

    MeterWr645_obj_list_clear(instance, NULL, NULL);
    if (ctx->apdu_rx_len < 24) return SC_ERR_OTHER;
    if (ctx->channel == FR_698_CHL_IR
        && nd_mbase_infrared_auth_timeout(m) == 0)
        return SC_ERR_AUTHEN;
    nd_mbase_auth_timeout_645(m) = 0;
    uint8_t *rand8 = nd_mbase_rand8_645(m);
    mem_swap_cpy(rand8, &apdu[16], 8);
    ret = read_esam_no(instance, buf, sizeof(buf));
    (void)ret;
    memcpy(&buf[13], rand8, 8);
    ret = write_esam(instance, 0x80080803, &buf[5], 16);
    if (ret < 0) return SC_ERR_AUTHEN;
    for (uint8_t i = 0; i < 8; i++) {
        if (buf[5 + i] != apdu[15 - i]) return SC_ERR_AUTHEN;
    }
    ret = read_esam_random(instance, 4, buf);
    if (ret < 0) return SC_ERR_AUTHEN;
    mem_swap_cpy(p_tx, buf, 4);
    p_tx += 4;
    ret = read_esam_serial_number(instance, buf);
    if (ret < 0) return SC_ERR_AUTHEN;
    mem_swap_cpy(p_tx, buf, 8);
    p_tx += 8;
    uint8_t tbuf[2] = { 0 };
    ret = nd_get_index_e2p_port(port, tbuf, mbase_block_parameter, AuthTime_DL645, 2);
    auth_tmr = (ret < 0) ? 30 : buf_to_uint16_lsb(tbuf);
    nd_mbase_auth_timeout_645(m) = auth_tmr * 60;
    *tx_len = (uint8_t)(p_tx - p_tx_cache);
    return 0;
}

static int dl645_esamcleartime(struct mbase_control_block_t *m, uint8_t *p_rx,
                               uint8_t *p_tx, uint8_t *tx_len,
                               struct context_645_t *ctx)
{
    (void)p_rx; (void)p_tx; (void)ctx;
    if (nd_mbase_auth_timeout_645(m) == 0)
        return SC_ERR_OTHER;
    nd_mbase_auth_timeout_645(m) = 0;
    *tx_len = 0;
    return 0;
}

static int dl645_Identity_auth_time_set(void *instance,
                                        struct mbase_control_block_t *m,
                                        uint8_t *p_rx, uint8_t *p_tx,
                                        uint8_t *tx_len,
                                        struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t time;
    (void)p_tx;
    if (ctx->channel == FR_698_CHL_IR
        && nd_mbase_infrared_auth_timeout(m) == 0)
        return SC_ERR_OTHER;
    if (nd_mbase_auth_timeout_645(m) == 0)
        return SC_ERR_OTHER;
    if (!Isbcddataarray(p_rx + 8, 2)) return SC_ERR_OTHER;
    time = (uint16_t)(p_rx[8] | ((uint16_t)p_rx[9] << 8));
    time = word_bcd_to_hex(time);
    if (time == 0) return SC_ERR_OTHER;
    nd_set_index_e2p_port(port, (uint8_t *)&time, mbase_block_parameter,
                          AuthTime_DL645, 2);
    nd_mbase_auth_timeout_645(m) = (uint32_t)time * 60;
    trigger_MeterWr645_record(instance, 0x070001FF, 0);
    *tx_len = 0;
    return 0;
}

static int dl645_ir_atuh_request_step1(void *instance,
                                       struct mbase_control_block_t *m,
                                       uint8_t *p_rx, uint8_t *p_tx,
                                       uint8_t *tx_len,
                                       struct context_645_t *ctx)
{
    uint8_t *p_tx_cache = p_tx;
    uint8_t buf[64] = { 0 }, tmp[16];
    if (ctx->apdu_rx_len < 16) return SC_ERR_OTHER;
    if (ctx->channel != FR_698_CHL_IR) return SC_ERR_OTHER;
    nd_mbase_infrared_auth_timeout(m) = 0;
    (void)read_esam_no(instance, buf, sizeof(buf));
    memcpy(tmp, &buf[5], 8);
    mem_swap_cpy(&tmp[8], &p_rx[8], 8);
    int k1_len = write_esam(instance, 0x80080803, tmp, 16);
    if (k1_len < 0) return SC_ERR_OTHER;
    mem_swap_cpy(p_tx, buf + 7, 6);
    p_tx += 6;
    if (read_esam_serial_number(instance, buf) < 0) return SC_ERR_OTHER;
    mem_swap_cpy(p_tx, buf, 8);
    p_tx += 8;
    mem_swap_cpy(p_tx, tmp, (uint16_t)k1_len);
    p_tx += k1_len;
    if (read_esam_random(instance, 8, buf) < 0) return SC_ERR_OTHER;
    mem_swap_cpy(p_tx, buf, 8);
    p_tx += 8;
    nd_mbase_esam_power_close_dly(m) = 60;
    *tx_len = (uint8_t)(p_tx - p_tx_cache);
    return 0;
}

static int dl645_ir_atuh_request_step2(void *instance,
                                       struct mbase_control_block_t *m,
                                       uint8_t *p_rx, uint8_t *p_tx,
                                       uint8_t *tx_len,
                                       struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[8];
    uint32_t temp;
    (void)p_tx;
    if (ctx->apdu_rx_len < 16) return SC_ERR_OTHER;
    if (ctx->channel != FR_698_CHL_IR) return SC_ERR_OTHER;
    nd_mbase_infrared_auth_timeout(m) = 0;
    mem_swap_cpy(buf, &p_rx[8], 8);
    if (write_esam(instance, 0x80060001, buf, 8) < 0) return SC_ERR_OTHER;
    nd_get_index_port(port, PARAM_BASE + IrAuthenTime, buf, 4);
    mem_swap_cpy(&temp, buf, 4);
    nd_mbase_auth_timeout_645(m) = 0;
    nd_mbase_infrared_auth_timeout(m) = temp * 60;
    *tx_len = 0;
    return 0;
}

int8_t safe_Authen03_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                         uint8_t *tx_len, struct context_645_t *ctx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance); uint8_t *p_err = p_tx;
    int err_byte;
    uint8_t tx_apdu_len = 0;

    if (ctx->SA == SA_TYPE_GENERAL645)
        return (int8_t)response_x_byte_err_645(p_err, SC_ERR_OTHER, 2, tx_len);
    if (ctx->SA == SA_TYPE_BROADECAST645) return -1;
    if (ctx->apdu_rx_len < 8)
        return (int8_t)response_x_byte_err_645(p_err, SC_ERR_OTHER, 2, tx_len);
    if (nd_mbase_mac_suspend_state(m) == true)
        return (int8_t)response_x_byte_err_645(p_err, SC_ERR_HALT, 2, tx_len);
    memcpy(p_tx, p_rx, 4);
    p_tx += 4;
    *tx_len = 4;
    uint32_t di = buf_to_uint32_lsb(p_rx);
    memcpy(nd_mbase_handler_code(m), p_rx + 4, 4);
    uint8_t idx = (uint8_t)(di >> 8);
    if ((di & 0xFFFF00FFu) == 0x070000FFu && idx <= 3u) {
        switch (idx) {
        case 0: err_byte = dl645_remote_authenticate(instance, m, p_rx, p_tx, &tx_apdu_len, ctx); break;
        case 1: err_byte = dl645_Identity_auth_time_set(instance, m, p_rx, p_tx, &tx_apdu_len, ctx); break;
        case 2: err_byte = dl645_esamcleartime(m, p_rx, p_tx, &tx_apdu_len, ctx); break;
        default: err_byte = dl645_ir_atuh_request_step2(instance, m, p_rx, p_tx, &tx_apdu_len, ctx); break;
        }
    } else if (di == 0x078003FFu) {
        err_byte = dl645_ir_atuh_request_step1(instance, m, p_rx, p_tx, &tx_apdu_len, ctx);
    } else {
        err_byte = SC_ERR_OTHER;
    }
    if (err_byte == 0) {
        *tx_len = (uint8_t)(*tx_len + tx_apdu_len);
        return 0;
    }
    if (err_byte > 0)
        return (int8_t)response_x_byte_err_645(p_err, (uint16_t)err_byte, 2, tx_len);
    return -1;
}
