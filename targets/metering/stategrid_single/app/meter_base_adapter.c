#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"

#include <stddef.h>

#pragma GCC optimize("no-inline")

#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/core/utils/utils.h"

static struct mbase_control_block_t *mb(void *instance)
{
    stategrid_context_t *ctx = instance;

    return ctx != NULL ? ctx->mbase : NULL;
}

struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    return mb(instance);
}

/* Row views of the 698 session table stay consumer ports: the protocol reads
 * one client row directly and the profile component cannot index the packed
 * aggregate itself. */
uint32_t (*nd_mb_connect_timeout_ptr(void *instance))[2]
{
    return nd_mbase_connect_timeout(mb(instance));
}

uint32_t (*nd_mb_esam_connect_timeout_ptr(void *instance))[2]
{
    return nd_mbase_esam_connect_timeout(mb(instance));
}

uint8_t (*nd_mb_connect_status_ptr(void *instance))[2]
{
    return nd_mbase_connect_status(mb(instance));
}

uint32_t (*nd_mb_connect_timeout_cnt_ptr(void *instance))[2]
{
    return nd_mbase_connect_timeout_cnt(mb(instance));
}

int nd_mb_valid(void *instance)
{
    return mb(instance) != NULL;
}

void nd_mb_save_report_2015_state(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    struct mbase_control_block_t *mbase_cb = mb(instance);
    uint32_t addr = ((uint32_t)RES_DEV_EEPROM << 24)
                    + ((uint32_t)mbase_block_persistent_eprom << 16)
                    + nd_mbase_offset_report_2015state()
                    - nd_mbase_offset_persistent_section_start();

    nd_set_offset_port(port, addr,
                       (uint8_t *)&nd_mbase_report_2015state(mbase_cb)[0],
                       4 * 4);
}

void nd_mb_save_active_report_state(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    struct mbase_control_block_t *mbase_cb = mb(instance);
    uint32_t addr = ((uint32_t)RES_DEV_EEPROM << 24)
                    + ((uint32_t)mbase_block_persistent_eprom << 16)
                    + nd_mbase_offset_active_report_CMDtype()
                    - nd_mbase_offset_persistent_section_start();
    uint32_t len = nd_mbase_offset_active_report_retry_cnt()
                   - nd_mbase_offset_active_report_CMDtype()
                   + sizeof(nd_mbase_active_report_retry_cnt(mbase_cb));

    nd_set_offset_port(port, addr,
                       (uint8_t *)&nd_mbase_active_report_CMDtype(mbase_cb),
                       len);
}

uint32_t nd_mb_offset_limit_t_max(void)
{
    return nd_mbase_offset_Limit_T_Max();
}

uint32_t nd_mb_offset_limit_t_min(void)
{
    return nd_mbase_offset_Limit_T_Min();
}

uint32_t nd_mb_offset_active_energy_cal_word(void)
{
    return nd_mbase_offset_active_energy_cal_word();
}

uint32_t nd_mb_offset_lcd_autodis_list_num(void)
{
    return nd_mbase_offset_lcd_autodis_list_num();
}

uint32_t nd_mb_offset_lcd_poweron_all_dis_time(void)
{
    return nd_mbase_offset_lcd_poweron_all_dis_time();
}


uint32_t nd_mb_offset_baut_rs485(void)
{
    return nd_mbase_offset_Baut_rs485();
}

uint32_t nd_mb_offset_factor_mode(void)
{
    return nd_mbase_offset_factor_mode();
}

uint32_t nd_mb_offset_lcd_autodis_keep_sec(void)
{
    return nd_mbase_offset_lcd_autodis_keep_sec();
}

uint32_t nd_mb_offset_lcd_keydis_keep_sec(void)
{
    return nd_mbase_offset_lcd_keydis_keep_sec();
}

uint32_t nd_mb_offset_lcd_keydis_list_num(void)
{
    return nd_mbase_offset_lcd_keydis_list_num();
}

uint32_t nd_mb_offset_baut_plc(void)
{
    return nd_mbase_offset_Baut_plc();
}

uint32_t nd_mb_offset_meter_no(void)
{
    return nd_mbase_offset_meterNo();
}

uint32_t nd_mb_offset_relay_ctl_mode(void)
{
    return nd_mbase_offset_relay_ctl_mode();
}

uint32_t nd_mb_offset_over_current_threshold(void)
{
    return nd_mbase_offset_OverCurrent_threshold();
}

uint32_t nd_mb_offset_zero_line_errs_duration_para(void)
{
    return nd_mbase_offset_ZeroLineErrS_duration_para();
}

uint32_t nd_mb_offset_report_2015mode(void)
{
    return nd_mbase_offset_report_2015mode();
}

int64_t nd_mb_cal_active_energy(void *instance, uint8_t fee, uint8_t type)
{
    return Get_Cal_Active_Energy_T(instance, fee, type);
}

int64_t nd_mb_active_energy_tabc(void *instance, uint8_t phase, uint8_t fee,
                                 uint8_t type, uint8_t pn)
{
    return Get_Active_Energy_TABC(instance, phase, fee, type, pn);
}

uint32_t nd_mb_offset_persistent_section_start(void)
{
    return nd_mbase_offset_persistent_section_start();
}

uint32_t nd_mb_offset_sta(void)
{
    return nd_mbase_offset_sta();
}

uint32_t nd_mb_offset_tsa(void)
{
    return nd_mbase_offset_tsa();
}

uint32_t nd_mb_offset_no_filt(void)
{
    return nd_mbase_offset_no_filt();
}

uint32_t nd_mb_offset_report_mode_645(void)
{
    return nd_mbase_offset_report_mode_645();
}

uint32_t nd_mb_offset_energy_point(void)
{
    return nd_mbase_offset_energy_point();
}

uint32_t nd_mb_offset_over_current_duration_para(void)
{
    return nd_mbase_offset_OverCurrent_duration_para();
}

uint32_t nd_mb_offset_power_point(void)
{
    return nd_mbase_offset_power_point();
}

uint32_t nd_mb_offset_active_report_sec_limit(void)
{
    return nd_mbase_offset_active_report_sec_limit();
}

uint32_t nd_mb_offset_lcd_12_mean(void)
{
    return nd_mbase_offset_lcd_12_mean();
}

uint32_t nd_mb_offset_active_flag(void)
{
    return nd_mbase_offset_active_flag();
}

uint32_t nd_mb_offset_minute_freeze_seq(void)
{
    return nd_mbase_offset_minute_freeze_seq();
}

uint32_t nd_mb_offset_power_on_sec_accum(void)
{
    return nd_mbase_offset_power_on_sec_accum();
}

uint32_t nd_mb_offset_record_rollback_flag(void)
{
    return nd_mbase_offset_record_rollback_flag();
}

int nd_mb_get_valid(void *instance)
{
    return mb(instance) != NULL;
}

int32_t nd_mb_get_voltage_battery(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? (int32_t)*&nd_mbase_voltage_battery(m) : 0;
}

int32_t nd_mb_get_esam_chip_abnormal(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? nd_wire_status_to_semantic(*&nd_mbase_esam_chip_abnormal(m))
                     : 0;
}

int32_t nd_mb_get_auth_on(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_AuthOn(m) : 0;
}

int32_t nd_mb_get_term_auth_timeout(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? (int32_t)*&nd_mbase_term_auth_timeout(m) : 0;
}

void nd_mb_set_term_auth_timeout(void *instance, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        *&nd_mbase_term_auth_timeout(m) = (uint32_t)value;
    }
}

int32_t nd_mb_get_infrared_auth_timeout(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? (int32_t)*&nd_mbase_infrared_auth_timeout(m) : 0;
}

int32_t nd_mb_get_factor_mode(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_factor_mode(m) : 0;
}

int32_t nd_mb_get_key_state(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_key_state(m) : 0;
}

void nd_mb_set_backlight_tmr(void *instance, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        *&nd_mbase_BackLightTmr(m) = (uint16_t)value;
    }
}

void nd_mb_set_commdisp_ir485(void *instance, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        *&nd_mbase_commdisp_ir485(m) = (uint8_t)value;
    }
}

void nd_mb_set_commdisp_plc(void *instance, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        *&nd_mbase_commdisp_plc(m) = (uint8_t)value;
    }
}

int32_t nd_mb_get_lcd_autodis_keep_sec(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_lcd_autodis_keep_sec(m) : 0;
}

int32_t nd_mb_get_lcd_autodis_list_num(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_lcd_autodis_list_num(m) : 0;
}

int32_t nd_mb_get_power_on_sec_accum(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? (int32_t)*&nd_mbase_power_on_sec_accum(m) : 0;
}

int32_t nd_mb_get_poweron_active_report_dly(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_poweron_active_report_dly(m) : 0;
}

int32_t nd_mb_get_active_report_sec_limit(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_active_report_sec_limit(m) : 0;
}

int32_t nd_mb_get_active_report_cmdtype(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_active_report_CMDtype(m) : 0;
}

void nd_mb_set_active_report_cmdtype(void *instance, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        *&nd_mbase_active_report_CMDtype(m) = (uint16_t)value;
    }
}

int32_t nd_mb_get_report_2015_cache(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? (int32_t)*&nd_mbase_report_2015state_cache(m) : 0;
}

void nd_mb_set_report_2015_cache(void *instance, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        *&nd_mbase_report_2015state_cache(m) = (uint32_t)value;
    }
}

int32_t nd_mb_get_report_2015_mode(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? (int32_t)*&nd_mbase_report_2015mode(m) : 0;
}

int32_t nd_mb_get_report_piid(void *instance)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? *&nd_mbase_report_piid(m) : 0;
}

void nd_mb_set_report_piid(void *instance, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        *&nd_mbase_report_piid(m) = (uint8_t)value;
    }
}

int32_t nd_mb_get_power_state(void *instance)
{
    if (mb(instance) == NULL) {
        return 0;
    }
    return nd_wire_power_to_semantic(
        ((stategrid_context_t *)instance)->ac_power_status);
}

int32_t nd_mb_get_connect_timeout(void *instance, uint16_t channel,
                                  uint16_t client)
{
    if (mb(instance) == NULL) {
        return 0;
    }
    return (int32_t)nd_mb_connect_timeout_ptr(instance)[channel][client];
}

void nd_mb_set_connect_timeout(void *instance, uint16_t channel,
                               uint16_t client, int32_t value)
{
    if (mb(instance) != NULL) {
        nd_mb_connect_timeout_ptr(instance)[channel][client] = (uint32_t)value;
    }
}

int32_t nd_mb_get_esam_connect_timeout(void *instance, uint16_t channel,
                                       uint16_t client)
{
    if (mb(instance) == NULL) {
        return 0;
    }
    return (int32_t)nd_mb_esam_connect_timeout_ptr(instance)[channel][client];
}

void nd_mb_set_esam_connect_timeout(void *instance, uint16_t channel,
                                    uint16_t client, int32_t value)
{
    if (mb(instance) != NULL) {
        nd_mb_esam_connect_timeout_ptr(instance)[channel][client] =
            (uint32_t)value;
    }
}

int32_t nd_mb_get_connect_status(void *instance, uint16_t channel,
                                 uint16_t client)
{
    if (mb(instance) == NULL) {
        return 0;
    }
    return nd_mb_connect_status_ptr(instance)[channel][client];
}

void nd_mb_set_connect_status(void *instance, uint16_t channel,
                              uint16_t client, int32_t value)
{
    if (mb(instance) != NULL) {
        nd_mb_connect_status_ptr(instance)[channel][client] = (uint8_t)value;
    }
}

int32_t nd_mb_get_connect_timeout_cnt(void *instance, uint16_t channel,
                                      uint16_t client)
{
    if (mb(instance) == NULL) {
        return 0;
    }
    return (int32_t)nd_mb_connect_timeout_cnt_ptr(instance)[channel][client];
}

void nd_mb_set_connect_timeout_cnt(void *instance, uint16_t channel,
                                   uint16_t client, int32_t value)
{
    if (mb(instance) != NULL) {
        nd_mb_connect_timeout_cnt_ptr(instance)[channel][client] =
            (uint32_t)value;
    }
}

int32_t nd_mb_get_current_connect_channel(void *instance, uint16_t client)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? nd_mbase_current_connect_channel(m)[client] : 0;
}

void nd_mb_set_current_connect_channel(void *instance, uint16_t client,
                                       int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        nd_mbase_current_connect_channel(m)[client] = (uint8_t)value;
    }
}

void nd_mb_set_clientaddr(void *instance, uint16_t channel, int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        nd_mbase_clientaddr(m)[channel] = (uint8_t)value;
    }
}

int32_t nd_mb_get_report_2015_state(void *instance, uint16_t channel)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? (int32_t)nd_mbase_report_2015state(m)[channel] : 0;
}

void nd_mb_set_report_2015_state(void *instance, uint16_t channel,
                                 int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        nd_mbase_report_2015state(m)[channel] = (uint32_t)value;
    }
}

int32_t nd_mb_get_active_report_retry_cnt(void *instance, uint16_t type)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? nd_mbase_active_report_retry_cnt(m)[type] : 0;
}

void nd_mb_set_active_report_retry_cnt(void *instance, uint16_t type,
                                       int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        nd_mbase_active_report_retry_cnt(m)[type] = (uint8_t)value;
    }
}

int32_t nd_mb_get_active_report_retry_dly(void *instance, uint16_t type)
{
    struct mbase_control_block_t *m = mb(instance);
    return m != NULL ? nd_mbase_active_report_retry_dly(m)[type] : 0;
}

void nd_mb_set_active_report_retry_dly(void *instance, uint16_t type,
                                       int32_t value)
{
    struct mbase_control_block_t *m = mb(instance);
    if (m != NULL) {
        nd_mbase_active_report_retry_dly(m)[type] = (uint8_t)value;
    }
}

void nd_mb_get_tsa(void *instance, uint8_t *buf, uint16_t length)
{
    const uint8_t *src;
    uint16_t i;
    struct mbase_control_block_t *m = mb(instance);

    if (m == NULL) {
        return;
    }
    src = nd_mbase_tsa(m);
    for (i = 0; i < length; i++) {
        buf[i] = src[i];
    }
}

void nd_mb_get_report_random_data(void *instance, uint8_t *buf,
                                  uint16_t length)
{
    const uint8_t *src;
    uint16_t i;
    struct mbase_control_block_t *m = mb(instance);

    if (m == NULL) {
        return;
    }
    src = nd_mbase_report_random_data(m);
    for (i = 0; i < length; i++) {
        buf[i] = src[i];
    }
}

void nd_mb_do_save_active_report_state(void *instance)
{
    if (mb(instance) != NULL) {
        nd_mb_save_active_report_state(instance);
    }
}

void nd_mb_do_save_report_2015_state(void *instance)
{
    if (mb(instance) != NULL) {
        nd_mb_save_report_2015_state(instance);
    }
}
