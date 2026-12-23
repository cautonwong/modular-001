#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dl645/nd645_types.h"
#include "targets/metering/stategrid_single/protocol645/ctl_03_SafeAuthen.h"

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
    uint8_t groups = (uint8_t)((len - 18u) / 4u);
    swap_blocks(p, groups, 4);
    for (uint8_t i = 0; i < 6; i++) swap_buffer(p + 4 * groups + 3 * i, 3);
}

static void decrypt_data_swap(uint8_t *p, uint8_t len, uint32_t id)
{
    uint8_t id_tmp[4] = {
        (uint8_t)(id >> 24), (uint8_t)(id >> 16), (uint8_t)(id >> 8), (uint8_t)id
    };
    if (len > 4) {
        ndv_memcopy(p, p + 4, (uint16_t)(len - 4));
        len = (uint8_t)(len - 4);
    }
    if (id_tmp[0] != 0x04) {
        swap_buffer(p, len);
        return;
    }
    switch (id_tmp[1]) {
    case 0x00:
        if (id_tmp[2] == 0x04 && id_tmp[3] == 0x0F) {
            swap_blocks(p, 2, 4);
            swap_buffer(p + 8, 3);
        } else {
            swap_buffer(p, len);
        }
        break;
    case 0x01:
    case 0x02:
    case 0x07:
        swap_blocks(p, (uint8_t)(len / 3), 3);
        break;
    case 0x05:
        swap_blocks(p, (uint8_t)(len / 4), 4);
        break;
    case 0x06:
        step_fee_swap(p, len);
        break;
    case 0x04:
        if (id_tmp[2] == 0x01 || id_tmp[2] == 0x02) swap_buffer(p, 4);
        else swap_buffer(p, len);
        break;
    default:
        swap_buffer(p, len);
        break;
    }
}

int8_t security_decode_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                           uint8_t *tx_len, struct context_645_t *ctx)
{
    uint8_t buf[160] = { 0 };
    uint8_t password[4] = { 0 };
    uint32_t esam_addr;
    uint16_t payload_len;
    (void)p_tx;
    (void)tx_len;

    if (nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) == 0) return RS_ERR_PASS;
    switch (ctx->ctrl) {
    case 0x1c: esam_addr = 0x8012C082; break;
    case 0x14: esam_addr = 0x8012C083; break;
    case 0x1A: esam_addr = 0x8012C084; break;
    case 0x19:
    case 0x1b: esam_addr = 0x8012C085; break;
    default: return -RS_ERR_OTHERS;
    }
    uint8_t *apdu = p_rx;
    uint16_t k1_offset = 0;
    uint32_t di = 0;
    if (ctx->ctrl == 0x14) {
        if (ctx->apdu_rx_len < 16) return -RS_ERR_OTHERS;
        memcpy(&di, apdu, 4);
        apdu += 4; k1_offset += 4;
        memcpy(password, apdu, 4);
        apdu += 4; k1_offset += 4;
        memcpy(nd_mbase_handler_code(nd_mb_mbase(instance)), apdu, 4);
        apdu += 4; k1_offset += 4;
        payload_len = (uint16_t)(ctx->apdu_rx_len - k1_offset - 4);
        mem_swap_cpy(buf, apdu, payload_len);
        apdu += payload_len;
        mem_swap_cpy(buf + payload_len, apdu, 4);
        payload_len = (uint16_t)(payload_len + 4);
    } else {
        if (ctx->apdu_rx_len < 8) return -RS_ERR_OTHERS;
        memcpy(password, apdu, 4);
        apdu += 4; k1_offset += 4;
        memcpy(nd_mbase_handler_code(nd_mb_mbase(instance)), apdu, 4);
        apdu += 4; k1_offset += 4;
        payload_len = (uint16_t)(ctx->apdu_rx_len - k1_offset);
        mem_swap_cpy(buf, apdu, payload_len);
    }
    int ret = write_esam(instance, esam_addr, buf, payload_len);
    if (ret < 0) return -SC_ERR_ESAM;
    uint8_t decode_len = (uint8_t)ret;
    if (ctx->ctrl == 0x1b) {
        mem_swap_cpy(&p_rx[8], buf, decode_len);
        swap_buffer(&p_rx[12], 8);
        ctx->apdu_rx_len = (uint16_t)(8 + decode_len);
    } else if (ctx->ctrl == 0x14) {
        if (decode_len < 1 || (uint8_t)(buf[0] + 1) != decode_len)
            return -RS_ERR_OTHERS;
        decode_len--;
        decrypt_data_swap(&buf[1], decode_len, di);
        ndv_memcopy(&p_rx[12], &buf[1], decode_len);
        ctx->apdu_rx_len = (uint16_t)(4 + 8 + (decode_len - 4));
    } else {
        ndv_memcopy(&p_rx[8], buf, decode_len);
        ctx->apdu_rx_len = (uint16_t)(8 + decode_len);
    }
    *(p_rx - 1) = (uint8_t)ctx->apdu_rx_len;
    return 1;
}

int8_t security_judge_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                          uint8_t *tx_len, struct context_645_t *ctx)
{
    int8_t err = 0;
    uint32_t di = 0;

    switch (ctx->password[0]) {
    case DL645_PA_PLAIN_02:
    case DL645_PA_PLAIN_04:
        if (nd645_cmp_password(instance, ctx->password) == 0) {
            if (ctx->ctrl == 0x14) memcpy(&di, p_rx, 4);
            if ((nd_mbase_metertype(nd_mb_mbase(instance)) & F_Password_En)
                || ctx->ctrl == 0x1B || ctx->ctrl == 0x1C
                || di == 0x04001503u) err = 1;
        } else {
            err = -RS_ERR_PASS;
        }
        break;
    case DL645_PA_SC_CIPHER:
        if (nd_mbase_mac_suspend_state(nd_mb_mbase(instance)) == true)
            err = -RS_ERR_OTHERS;
        else
            err = security_decode_645(instance, p_rx, p_tx, tx_len, ctx);
        break;
    case DL645_PA_SC_PLAINMAC:
    default:
        err = -RS_ERR_OTHERS;
        break;
    }
    if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == true) err = 1;
    return err;
}

static int dl645_remote_authenticate(void *instance, uint8_t *p_rx,
                                     uint8_t *p_tx, uint8_t *tx_len,
                                     struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *apdu = p_rx;
    uint8_t *p_tx_cache = p_tx;
    uint8_t buf[64] = { 0 };
    uint32_t auth_tmr;
    int ret;

    MeterWr645_obj_list_clear(instance, NULL, NULL);
    if (ctx->channel == FR_698_CHL_IR
        && nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) == 0)
        return SC_ERR_AUTHEN;
    nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) = 0;
    mem_swap_cpy(nd_mbase_rand8_645(nd_mb_mbase(instance)), &apdu[16], 8);
    ret = read_esam_no(instance, buf, sizeof(buf));
    (void)ret;
    memmove(buf, &buf[5], 8);
    memcpy(&buf[8], nd_mbase_rand8_645(nd_mb_mbase(instance)), 8);
    ret = write_esam(instance, 0x80080803, buf, 16);
    if (ret < 0) return SC_ERR_AUTHEN;
    uint8_t tmp[8];
    mem_swap_cpy(tmp, &apdu[8], 8);
    if (mem_compare(buf, tmp, 8) != 0) return SC_ERR_AUTHEN;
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
    nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) = auth_tmr * 60;
    *tx_len = (uint8_t)(p_tx - p_tx_cache);
    return 0;
}

static int dl645_esamcleartime(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                               uint8_t *tx_len, struct context_645_t *ctx)
{
    (void)instance; (void)p_rx; (void)p_tx; (void)ctx;
    if (nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) == 0)
        return SC_ERR_OTHER;
    nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) = 0;
    *tx_len = 0;
    return 0;
}

static int dl645_Identity_auth_time_set(void *instance, uint8_t *p_rx,
                                        uint8_t *p_tx, uint8_t *tx_len,
                                        struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t time = 0;
    (void)p_tx;
    if (ctx->channel == FR_698_CHL_IR
        && nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) == 0)
        return SC_ERR_OTHER;
    if (nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) == 0)
        return SC_ERR_OTHER;
    if (!Isbcddataarray(p_rx + 8, 2)) return SC_ERR_OTHER;
    ndv_memcopy(&time, p_rx + 8, 2);
    time = word_bcd_to_hex((uint16_t)time);
    if (time == 0) return SC_ERR_OTHER;
    nd_set_index_e2p_port(port, (uint8_t *)&time, mbase_block_parameter,
                          AuthTime_DL645, 2);
    nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) = time * 60;
    trigger_MeterWr645_record(instance, 0x070001FF, 0);
    *tx_len = 0;
    return 0;
}

static int dl645_ir_atuh_request_step1(void *instance, uint8_t *p_rx,
                                       uint8_t *p_tx, uint8_t *tx_len,
                                       struct context_645_t *ctx)
{
    uint8_t *p_tx_cache = p_tx;
    uint8_t buf[64] = { 0 }, tmp[16] = { 0 }, meter_number[6];
    if (ctx->channel != FR_698_CHL_IR) return SC_ERR_OTHER;
    nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) = 0;
    (void)read_esam_no(instance, buf, sizeof(buf));
    memcpy(tmp, &buf[5], 8);
    memcpy(meter_number, &tmp[2], 6);
    mem_swap_cpy(&tmp[8], &p_rx[8], 8);
    int k1_len = write_esam(instance, 0x80080803, tmp, 16);
    if (k1_len < 0) return SC_ERR_OTHER;
    mem_swap_cpy(p_tx, meter_number, 6);
    p_tx += 6;
    if (read_esam_serial_number(instance, buf) < 0) return SC_ERR_OTHER;
    mem_swap_cpy(p_tx, buf, 8);
    p_tx += 8;
    mem_swap_cpy(p_tx, tmp, (uint16_t)k1_len);
    p_tx += k1_len;
    if (read_esam_random(instance, 8, buf) < 0) return SC_ERR_OTHER;
    mem_swap_cpy(p_tx, buf, 8);
    p_tx += 8;
    nd_mbase_esam_power_close_dly(nd_mb_mbase(instance)) = 60;
    *tx_len = (uint8_t)(p_tx - p_tx_cache);
    return 0;
}

static int dl645_ir_atuh_request_step2(void *instance, uint8_t *p_rx,
                                       uint8_t *p_tx, uint8_t *tx_len,
                                       struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[8] = { 0 };
    uint32_t temp;
    (void)p_tx;
    if (ctx->channel != FR_698_CHL_IR) return SC_ERR_OTHER;
    nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) = 0;
    mem_swap_cpy(buf, &p_rx[8], 8);
    if (write_esam(instance, 0x80060001, buf, 8) < 0) return SC_ERR_OTHER;
    nd_get_index_port(port, PARAM_BASE + IrAuthenTime, buf, 4);
    mem_swap_cpy(&temp, buf, 4);
    nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) = 0;
    nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) = temp * 60;
    *tx_len = 0;
    return 0;
}

int8_t safe_Authen03_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                         uint8_t *tx_len, struct context_645_t *ctx)
{
    uint8_t *p_err = p_tx;
    int err_byte;
    uint8_t tx_apdu_len = 0;

    if (ctx->SA == SA_TYPE_GENERAL645)
        return (int8_t)response_x_byte_err_645(p_err, SC_ERR_OTHER, 2, tx_len);
    if (ctx->SA == SA_TYPE_BROADECAST645) return -1;
    if (ctx->apdu_rx_len < 8)
        return (int8_t)response_x_byte_err_645(p_err, SC_ERR_OTHER, 2, tx_len);
    if (nd_mbase_mac_suspend_state(nd_mb_mbase(instance)) == true)
        return (int8_t)response_x_byte_err_645(p_err, SC_ERR_HALT, 2, tx_len);
    memcpy(p_tx, p_rx, 4);
    p_tx += 4;
    *tx_len = 4;
    uint32_t di = 0;
    memcpy(&di, p_rx, 4);
    memcpy(nd_mbase_handler_code(nd_mb_mbase(instance)), p_rx + 4, 4);
    switch (di) {
    case 0x070000FFu:
        err_byte = dl645_remote_authenticate(instance, p_rx, p_tx, &tx_apdu_len, ctx);
        break;
    case 0x070001FFu:
        err_byte = dl645_Identity_auth_time_set(instance, p_rx, p_tx, &tx_apdu_len, ctx);
        break;
    case 0x070002FFu:
        err_byte = dl645_esamcleartime(instance, p_rx, p_tx, &tx_apdu_len, ctx);
        break;
    case 0x070003FFu:
        err_byte = dl645_ir_atuh_request_step2(instance, p_rx, p_tx, &tx_apdu_len, ctx);
        break;
    case 0x078003FFu:
        err_byte = dl645_ir_atuh_request_step1(instance, p_rx, p_tx, &tx_apdu_len, ctx);
        break;
    default:
        err_byte = SC_ERR_OTHER;
        break;
    }
    if (err_byte == 0) {
        *tx_len = (uint8_t)(*tx_len + tx_apdu_len);
        return 0;
    }
    if (err_byte > 0)
        return (int8_t)response_x_byte_err_645(p_err, (uint16_t)err_byte, 2, tx_len);
    return -1;
}
