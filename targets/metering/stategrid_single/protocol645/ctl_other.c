#include "targets/metering/stategrid_single/protocol645/645id_table.h"

#include <stdbool.h>
#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl645/nd645_request.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/services/time_format/time_format.h"
#include "targets/metering/stategrid_single/app/channels.h"
#include "targets/metering/stategrid_single/app/relay_control_adapter.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol645/ctl_03_SafeAuthen.h"
#include "targets/metering/stategrid_single/protocol645/ctl_other.h"
#include "targets/metering/stategrid_single/protocol645/dl645_policy.h"

#define PARAM_BASE  ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter << 16))
#define STATIC_BASE ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16))

static unsigned char Cmp_RemoteCtlTime(void *instance, uint8_t *Addr);

static void save_time_entry(void *instance, int32_t id)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t temp[7], buffer[7];
    rtc_get_from_tm(instance, temp);
    mem_swap_cpy(buffer, temp, 7);
    nd_set_index_port(port, PARAM_BASE + id, buffer, 7);
}

static signed char addr_result(uint8_t maddr_type, signed char status)
{
    if (maddr_type == SA_TYPE_BROADECAST645) return -1;
    return status;
}

signed char Broadcast_timeadj(void *instance, uint8_t chl, uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t maddr_type = 0xFF;
    uint8_t buf[7] = { 0 }, temp[10] = { 0 };
    int32_t lng1 = 0, lng2 = 0;

    if (nd645_addr_match(p_rx + 1, nd_mbase_tsa(m), 0) == 0)
        maddr_type = SA_TYPE_SINGLE645;
    else if (nd645_addr_match(p_rx + 1, nd_mbase_tsa(m), 1) == 0)
        maddr_type = SA_TYPE_GENERAL645;
    else if (nd645_addr_all(p_rx + 1, 0x99) == 0)
        maddr_type = SA_TYPE_BROADECAST645;
    else
        return -1;

    if (*(p_rx + 9) == 6) {
        if ((nd_mbase_metertype(m) & F_Password_En) == 0 && chl == chl_ir_698
            && nd_mbase_infrared_auth_timeout(m) == 0
            && nd_mbase_factor_mode(m) == false) {
            return addr_result(maddr_type, RS_ERR_OTHERS);
        }
        lng1 = ((int32_t)ctx->time.tm_hour * 60 + ctx->time.tm_min) * 60
               + ctx->time.tm_sec;
        if (lng1 > 86100 || lng1 < 301)
            return addr_result(maddr_type, RS_ERR_OTHERS);
        for (uint8_t i = 0; i < 3; i++) {
            nd_get_index_port(port, PARAM_BASE + Balance_Time + i, &buf[2], 2);
            mem_swap_cpy(buf, &buf[2], 2);
            if (buf[0] > 23 || buf[1] > 28) continue;
            if (buf[1] == ctx->time.tm_mday) {
                lng2 = (int32_t)buf[0] * 3600 - lng1;
                if (lng2 >= -300 && lng2 <= 300)
                    return addr_result(maddr_type, RS_ERR_OTHERS);
            }
        }
        buf[0] = (uint8_t)ctx->time.tm_mday;
        buf[1] = (uint8_t)(ctx->time.tm_mon + 1);
        buf[2] = (uint8_t)(ctx->time.tm_year + 1900 - 2000);
        lng1 = (int32_t)GetTotalDay(buf);
        buf[0] = BCD_BYTE(*(p_rx + 13));
        buf[1] = BCD_BYTE(*(p_rx + 14));
        buf[2] = BCD_BYTE(*(p_rx + 15));
        lng2 = (int32_t)GetTotalDay(buf);
        if (lng1 != lng2) return addr_result(maddr_type, RS_ERR_OTHERS);
        buf[0] = BCD_BYTE(*(p_rx + 12));
        buf[1] = BCD_BYTE(*(p_rx + 11));
        buf[2] = BCD_BYTE(*(p_rx + 10));
        buf[3] = BCD_BYTE(*(p_rx + 13));
        buf[4] = BCD_BYTE(*(p_rx + 14));
        if (Time_Format_Check(buf) != 0 || Date_Format_Check(&buf[3]) != 0)
            return addr_result(maddr_type, RS_ERR_OTHERS);
        buf[0] = BCD_BYTE(*(p_rx + 10));
        buf[1] = BCD_BYTE(*(p_rx + 11));
        buf[2] = BCD_BYTE(*(p_rx + 12));
        buf[3] = BCD_BYTE(*(p_rx + 13));
        buf[4] = BCD_BYTE(*(p_rx + 14));
        buf[5] = BCD_BYTE(*(p_rx + 15));
        buf[6] = GetWeek(&buf[3]);
        lng2 = (int32_t)GetTotalSec(buf);
        buf[0] = (uint8_t)ctx->time.tm_sec;
        buf[1] = (uint8_t)ctx->time.tm_min;
        buf[2] = (uint8_t)ctx->time.tm_hour;
        buf[3] = (uint8_t)ctx->time.tm_mday;
        buf[4] = (uint8_t)(ctx->time.tm_mon + 1);
        buf[5] = (uint8_t)(ctx->time.tm_year + 1900 - 2000);
        lng1 = (int32_t)GetTotalSec(buf);
        lng2 -= lng1;
        if (lng2 & 0x80000000) lng2 = ~lng2 + 1;
        if (lng2 <= 300 && nd_mbase_boardadjtime(m) != 0xAA) {
            save_time_entry(instance, BeforSetT_Time);
            nd_mbase_boardadjtime(m) = 0xAA;
            memcpy(buf, p_rx + 10, 6);
            write_mcu_rtc(0, buf, 7);
            read_mcu_rtc(0x00, &ctx->time);
            save_time_entry(instance, AfterSetT_Time);
            record_event_no_mesg_pro(instance, NULL, BroadcastTimeS, NULL, 1);
            after_Time_set_hook(instance);
            return addr_result(maddr_type, 0);
        }
    }
    return addr_result(maddr_type, RS_ERR_OTHERS);
}

signed char meteraddr_write(void *instance, uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (nd_mbase_factor_mode(m) == true
        || nd_mbase_CoverOpenS_status(m) == EVENT_SET) {
        if (nd645_addr_all(p_rx + 1, 0xAA) == 0 && *(p_rx + 9) == 6
            && BCD_Check(p_rx + 10, 6) == 0) {
            memcpy(nd_mbase_tsa(m), p_rx + 10, 6);
            nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_tsa(),
                               nd_mbase_tsa(m), 6);
            return 0;
        }
    }
    return -1;
}

signed char MulPort_set(void *instance, uint8_t chl, uint8_t *p_rx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t len = *(p_rx + 9);

    if (nd645_addr_match(p_rx + 1, nd_mbase_tsa(m), 0) != 0
        && nd645_addr_all(p_rx + 1, 0x99) != 0) return -1;
    if (len != 1) return RS_ERR_LEN;
    if (*(p_rx + 10) != 0 && *(p_rx + 10) != 2) return RS_ERR_OTHERS;
    if (chl == chl_ir_698 && (nd_mbase_metertype(m) & F_Password_En) == 0
        && nd_mbase_infrared_auth_timeout(m) == 0
        && nd_mbase_factor_mode(m) == false) {
        return RS_ERR_PASS;
    }
    nd_mbase_MulPortMode(m) = *(p_rx + 10);
    opreate_second_pluse(nd_mbase_MulPortMode(m) != F_PortSec ? 3 : 1);
    return nd645_addr_all(p_rx + 1, 0x99) == 0 ? -1 : 0;
}

static bool event_clear_common(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                               uint8_t *tx_len, struct context_645_t *ctx,
                               int8_t *ret)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (nd645_addr_match(p_rx + 1, nd_mbase_tsa(m), 0) != 0) return false;
    if (!nd645_ir_chl_check(instance, 0xFFFFFFFF, ctx->channel)) {
        *ret = -RS_ERR_PASS;
        return true;
    }
    memcpy(ctx->password, p_rx + 10, 4);
    *ret = security_judge_645(instance, p_rx + 10, p_tx, tx_len, ctx);
    return true;
}

signed char dl645_meter_clear(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                              uint8_t *tx_len, struct context_645_t *ctx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    int8_t ret = 0;
    uint8_t tmp[6], len = *(p_rx + 9);

    (void)len;
    if (!event_clear_common(instance, p_rx, p_tx, tx_len, ctx, &ret)) return -1;
    if (ret < 0) return (uint8_t)-ret;
    if (ctx->password[0] != DL645_PA_SC_CIPHER
        && ctx->password[0] != DL645_PA_PLAIN_02
        && nd_mbase_factor_mode(m) != true) return RS_ERR_PASS;
    if (ctx->password[0] == DL645_PA_SC_CIPHER) {
        if (nd_mbase_key_state(m) == false && nd_mbase_factor_mode(m) == false)
            return RS_ERR_PASS;
        if (ctx->apdu_rx_len != 16) return RS_ERR_LEN;
        memcpy(tmp, p_rx + 20, 6);
        if (BCD_Check(tmp, 6) != 0 || Cmp_RemoteCtlTime(instance, tmp))
            return RS_ERR_PASS;
        if (nd_mbase_factor_mode(m) == false)
            record_event_no_mesg_pro(instance, NULL, MeterClrS, NULL, 1);
        if (meter_clr(instance) == 0) return RS_ERR_OTHERS;
        return 0;
    }
    if (ctx->password[0] != DL645_PA_PLAIN_02) return RS_ERR_LEN;
    if (ctx->apdu_rx_len != 8) return RS_ERR_LEN;
    if (nd_mbase_factor_mode(m) == false)
        record_event_no_mesg_pro(instance, NULL, MeterClrS, NULL, 1);
    if (meter_clr(instance) == 0) return RS_ERR_OTHERS;
    return 0;
}

signed char dl645_event_clear(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                              uint8_t *tx_len, struct context_645_t *ctx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    int8_t ret = 0;
    uint8_t tmp[6];
    uint32_t id_645;

    if (!event_clear_common(instance, p_rx, p_tx, tx_len, ctx, &ret)) return -1;
    if (ret < 0) return (uint8_t)-ret;
    if (ctx->password[0] != DL645_PA_SC_CIPHER
        && ctx->password[0] != DL645_PA_PLAIN_02
        && ctx->password[0] != DL645_PA_PLAIN_04
        && nd_mbase_factor_mode(m) != true) return RS_ERR_PASS;
    if (ctx->password[0] == DL645_PA_SC_CIPHER) {
        if (ctx->apdu_rx_len != 20) return RS_ERR_LEN;
        id_645 = buf_to_uint32_lsb(p_rx + 20);
        if (id_645 != 0xFFFFFFFFu) {
            nd_mbase_flag_event_clear(m) = 0;
            return RS_ERR_OTHERS;
        }
        nd_mbase_flag_event_clear(m) = 0x5a;
        memcpy(tmp, p_rx + 24, 6);
        if (BCD_Check(tmp, 6) != 0 || Cmp_RemoteCtlTime(instance, tmp))
            return RS_ERR_PASS;
        event_clear_omd_add(instance, id_645, 0);
        event_clr(instance);
        record_event_no_mesg_pro(instance, NULL, EventClrS, NULL, 1);
        return 0;
    }
    if (ctx->apdu_rx_len != 12) return RS_ERR_LEN;
    id_645 = buf_to_uint32_lsb(p_rx + 18);
    if (id_645 != 0xFFFFFFFFu) {
        nd_mbase_flag_event_clear(m) = 0;
        return RS_ERR_OTHERS;
    }
    nd_mbase_flag_event_clear(m) = 0x5a;
    event_clear_omd_add(instance, id_645, 0);
    event_clr(instance);
    record_event_no_mesg_pro(instance, NULL, EventClrS, NULL, 1);
    return 0;
}

static unsigned char Cmp_RemoteCtlTime(void *instance, uint8_t *Addr)
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    unsigned long lng1, lng2;
    unsigned char buf[6] = { 0 }, buf1[6] = { 0 };

    buf[0] = (uint8_t)ctx->time.tm_sec;
    buf[1] = (uint8_t)ctx->time.tm_min;
    buf[2] = (uint8_t)ctx->time.tm_hour;
    buf[3] = (uint8_t)ctx->time.tm_mday;
    buf[4] = (uint8_t)(ctx->time.tm_mon + 1);
    buf[5] = (uint8_t)(ctx->time.tm_year + 1900 - 2000);
    lng1 = GetTotalSec(buf);
    mem_swap_cpy(buf, Addr, 6);
    if (buf[0] > 0x59) return 1;
    if (ChangeTime_Format_Check(&buf[1]) != 0) return 1;
    bcd_to_hex_array(buf1, buf, 6);
    lng2 = GetTotalSec(buf1);
    return lng1 > lng2 ? 1 : 0;
}

static void sta_set(struct mbase_control_block_t *m, uint8_t bits)
{
    nd_mbase_sta(m) |= bits;
}

static void sta_clr(struct mbase_control_block_t *m, uint8_t bits)
{
    nd_mbase_sta(m) &= (uint8_t)~bits;
}

signed char CommRemoteCtl_Process(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                  uint8_t *tx_len, struct context_645_t *ctx,
                                  uint16_t RemotCtrResult)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    stategrid_context_t *c = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t cmd = 0, tmp[6] = { 0 };
    int8_t ret;

    memcpy(ctx->password, p_rx + 10, 4);
    ret = security_judge_645(instance, p_rx + 10, p_tx, tx_len, ctx);
    if (ret < 0) {
        if (nd_mbase_auth_timeout_645(m) == 0) {
            RemotCtrResult = ERR_AUTHENTM_OVER;
            (void)RemotCtrResult;
            return RS_ERR_PASS;
        }
        return (uint8_t)-ret;
    }
    RemotCtrResult = 0;
    if (*(p_rx + 18) == 0x1B || *(p_rx + 18) == 0x1C) {
        if (*(p_rx + 10) == 0x98) memcpy(tmp, p_rx + 20, 6);
        else mem_swap_cpy(tmp, p_rx + 20, 6);
        if (Cmp_RemoteCtlTime(instance, tmp)) return RS_ERR_PASS;
        cmd = *(p_rx + 18);
    } else {
        if (nd_mbase_factor_mode(m) == false) {
            if ((nd_mbase_metertype(m) & F_Password_En) == 0 && ctx->channel == chl_ir_698
                && nd_mbase_infrared_auth_timeout(m) == 0) return RS_ERR_PASS;
            if (nd_mbase_mac_suspend_state(m) == true) return RS_ERR_PASS;
        }
        if (*(p_rx + 10) == 0x02) {
            if ((nd_mbase_metertype(m) & F_Password_En) == 0
                && nd_mbase_factor_mode(m) == false) return RS_ERR_PASS;
            mem_swap_cpy(tmp, p_rx + 20, 6);
        } else if (*(p_rx + 10) == 0x98) {
            memcpy(tmp, p_rx + 20, 6);
        } else {
            return RS_ERR_PASS;
        }
        cmd = *(p_rx + 18);
        if (BCD_Check(tmp, 6) != 0) return RS_ERR_PASS;
        if (Cmp_RemoteCtlTime(instance, tmp)) return RS_ERR_PASS;
    }
    switch (cmd) {
    case 0x1A:
        if (nd_mbase_sta(m) & F_RemoteRelayOn) return RS_ERR_PASS;
        sta_set(m, F_RemoteRelayOff);
        sta_clr(m, F_RemoteGaoJing0 | F_RemoteGaoJing1 | F_RemoteRelayOnAllow);
        nd_mbase_alarmmin(m) = 0;
        nd_get_index_port(port, PARAM_BASE + Remote_RelayOffTime, tmp, 2);
        mem_swap_cpy(&nd_mbase_alarmmin(m), tmp, 2);
        nd_mbase_alarmmin(m) = nd_mbase_alarmmin(m) * 60;
        if ((abs(nd_mbase_current_l(m)) > (nd_mbase_I_Prot(m) / 10))
            && nd_mbase_I_Prot(m) != 0) {
            nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60;
            RemotCtrResult = nd_mbase_alarmmin(m) > 0 ? CTRL_STATUE_RELAYOFF_DT
                                                       : CTRL_STATUE_RELAYOFF_IMAX;
        } else if (nd_mbase_alarmmin(m) > 0) {
            RemotCtrResult = CTRL_STATUE_RELAYOFF_DT;
        } else {
            nd_mbase_imaxmin(m) = 0;
            RemotCtrResult = CTRL_STATUE_RELAYOFF;
        }
        break;
    case 0x1B:
        sta_clr(m, F_RemoteGaoJing0 | F_RemoteGaoJing1 | F_RemoteRelayOff);
        nd_mbase_imaxmin(m) = 0;
        nd_mbase_alarmmin(m) = 0;
        RemotCtrResult = CTRL_STATUE_RELAYON_EN;
        if (nd_mbase_metertype(m) & (F_RelayonAuto_En + F_ExternRelay_En)) {
            sta_set(m, F_RemoteRelayOnDirect);
            sta_clr(m, F_RemoteRelayOnAllow);
        } else {
            sta_set(m, F_RemoteRelayOnAllow);
        }
        break;
    case 0x1C:
        sta_clr(m, F_RemoteGaoJing0 | F_RemoteGaoJing1 | F_RemoteRelayOff);
        if (nd_mbase_imaxmin(m) > 0) nd_mbase_imaxmin(m) = 0;
        if (nd_mbase_alarmmin(m) > 0) nd_mbase_alarmmin(m) = 0;
        sta_set(m, F_RemoteRelayOnDirect);
        sta_clr(m, F_RemoteRelayOnAllow);
        RemotCtrResult = CTRL_STATUE_RELAYON;
        break;
    case 0x1D:
    case 0x1E:
        if (nd_mbase_sta(m) & F_RemoteRelayOn) return RS_ERR_PASS;
        if ((nd_mbase_sta(m) & F_RemoteRelayOff)
            || ((nd_mbase_sta(m) & F_RemoteRelayOnAllow)
                && nd_mbase_sta(m) != (F_RemoteGaoJing0 + F_RemoteGaoJing1))) {
            return RS_ERR_PASS;
        }
        if (*(p_rx + 19) == 0) return RS_ERR_PASS;
        if (cmd == 0x1D) {
            sta_set(m, F_RemoteGaoJing0);
            sta_clr(m, F_RemoteGaoJing1);
        } else {
            sta_set(m, F_RemoteGaoJing1);
            sta_clr(m, F_RemoteGaoJing0);
        }
        nd_mbase_limitmin(m) = *(p_rx + 19) * 60 * 5;
        nd_mbase_alarmmin(m) = 0;
        if ((abs(nd_mbase_current_l(m)) > (nd_mbase_I_Prot(m) / 10))
            && nd_mbase_I_Prot(m) != 0) {
            nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60;
            RemotCtrResult = CTRL_STATUE_RELAYOFF_IMAX;
        } else {
            RemotCtrResult = CTRL_STATUE_RELAYOFF_ALARM;
        }
        break;
    case 0x2A:
        sta_set(m, F_RemoteAlarm);
        RemotCtrResult = CTRL_STATUE_ALARM_ON;
        break;
    case 0x2B:
        sta_clr(m, F_RemoteAlarm);
        RemotCtrResult = CTRL_STATUE_ALARM_OFF;
        break;
    case 0x3A:
        sta_set(m, F_RemoteRelayOn);
        nd_mbase_alarmmin(m) = 0;
        nd_mbase_imaxmin(m) = 0;
        nd_mbase_limitmin(m) = 0;
        if (nd_mbase_metertype(m) & (F_RelayonAuto_En + F_ExternRelay_En)) {
            sta_set(m, F_RemoteRelayOnDirect);
            sta_clr(m, F_RemoteRelayOnAllow);
        } else if (nd_mbase_sta(m)
                   & (F_RemoteRelayOff + F_RemoteGaoJing1 + F_RemoteGaoJing0)) {
            sta_set(m, F_RemoteRelayOnAllow);
        }
        sta_clr(m, F_RemoteRelayOff + F_RemoteGaoJing1 + F_RemoteGaoJing0);
        RemotCtrResult = CTRL_STATUE_BAODIAN_ON;
        break;
    case 0x3B:
        sta_clr(m, F_RemoteRelayOn);
        RemotCtrResult = CTRL_STATUE_BAODIAN_OFF;
        break;
    default:
        return RS_ERR_PASS;
    }
    (void)c;
    save_relay_state(instance);
    return 0;
}

unsigned char FrozeCmd_Check(void *instance, uint8_t chl, uint8_t *p_rx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t len = *(p_rx + 9);

    if ((nd_mbase_metertype(m) & F_Password_En) == 0 && chl == chl_ir_698
        && nd_mbase_infrared_auth_timeout(m) == 0
        && nd_mbase_factor_mode(m) == false) {
        return RS_ERR_PASS;
    }
    if (len != 4) return RS_ERR_LEN;
    if (*(p_rx + 10) == 0x99) {
        if (*(p_rx + 11) == 0x99 && *(p_rx + 12) == 0x99 && *(p_rx + 13) == 0x99) {
            nd_mbase_trigger_insfreeze_delay_sec(m) = 1;
            return 0;
        }
        return RS_ERR_OTHERS;
    }
    if (*(p_rx + 13) > 0x12 || *(p_rx + 13) < 0x01
        || *(p_rx + 12) > 0x31 || *(p_rx + 12) < 0x01
        || *(p_rx + 11) > 0x23 || *(p_rx + 10) > 0x59) return RS_ERR_OTHERS;
    return 0;
}

signed char ctl_freeze(void *instance, uint8_t chl, uint8_t *p_rx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (nd645_addr_match(p_rx + 1, nd_mbase_tsa(m), 0) != 0
        && nd645_addr_all(p_rx + 1, 0x99) != 0) return -1;
    uint8_t err = FrozeCmd_Check(instance, chl, p_rx);
    if (nd645_addr_all(p_rx + 1, 0x99) == 0) return -1;
    return err == 0 ? 0 : (signed char)err;
}

signed char chg_baut(void *instance, uint8_t *p_rx, struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t len = *(p_rx + 9), err;

    if (nd645_addr_match(p_rx + 1, nd_mbase_tsa(m), 0) != 0) return -1;
    if (!nd645_ir_chl_check(instance, 0xFFFFFFFF, ctx->channel)) return RS_ERR_PASS;
    err = len == 1 ? Comm485Baut_Check(*(p_rx + 10)) : RS_ERR_LEN;
    if (err != 0) return err;
    uint8_t code = dl645_baud_code(*(p_rx + 10));
    nd_mbase_Baut_rs485(m) = code;
    nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_baut_rs485(),
                       &nd_mbase_Baut_rs485(m), 1);
    nd_mbase_baud_chg(m) = 0x01;
    return 0;
}
