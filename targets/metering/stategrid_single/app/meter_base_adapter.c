#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"

#include <stddef.h>
#include <string.h>


#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/core/utils/utils.h"

__attribute__((noinline)) struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    stategrid_context_t *ctx = instance;

    return ctx != NULL ? ctx->mbase : NULL;
}

static int32_t mb_get32(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return m != NULL ? (int32_t)*(uint32_t *)((uint8_t *)m + off) : 0;
}

static int32_t mb_get16(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return m != NULL ? (int32_t)*(uint16_t *)((uint8_t *)m + off) : 0;
}

static int32_t mb_get8(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return m != NULL ? (int32_t)*(uint8_t *)((uint8_t *)m + off) : 0;
}

static void mb_set32(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m != NULL) *(uint32_t *)((uint8_t *)m + off) = (uint32_t)value;
}

static void mb_set16(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m != NULL) *(uint16_t *)((uint8_t *)m + off) = (uint16_t)value;
}

static void mb_set8(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m != NULL) *(uint8_t *)((uint8_t *)m + off) = (uint8_t)value;
}

uint32_t (*nd_mb_connect_timeout_ptr(void *instance))[2]
{
    return nd_mbase_connect_timeout(nd_mb_mbase(instance));
}

uint32_t (*nd_mb_esam_connect_timeout_ptr(void *instance))[2]
{
    return nd_mbase_esam_connect_timeout(nd_mb_mbase(instance));
}

uint8_t (*nd_mb_connect_status_ptr(void *instance))[2]
{
    return nd_mbase_connect_status(nd_mb_mbase(instance));
}

uint32_t (*nd_mb_connect_timeout_cnt_ptr(void *instance))[2]
{
    return nd_mbase_connect_timeout_cnt(nd_mb_mbase(instance));
}

int nd_mb_get_valid(void *instance)
{
    return nd_mb_mbase(instance) != NULL;
}

int nd_mb_valid(void *instance)
{
    return nd_mb_mbase(instance) != NULL;
}

static void mb_persist_save(void *instance, uint32_t off, uint8_t *buf,
                            uint16_t len)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr = ((uint32_t)RES_DEV_EEPROM << 24)
                    + ((uint32_t)mbase_block_persistent_eprom << 16)
                    + off - nd_mbase_offset_persistent_section_start();
    nd_set_offset_port(port, addr, buf, len);
}

void nd_mb_save_report_2015_state(void *instance)
{
    struct mbase_control_block_t *mbase_cb = nd_mb_mbase(instance);
    mb_persist_save(instance, nd_mbase_offset_report_2015state(),
                    (uint8_t *)&nd_mbase_report_2015state(mbase_cb)[0], 4 * 4);
}

void nd_mb_save_active_report_state(void *instance)
{
    struct mbase_control_block_t *mbase_cb = nd_mb_mbase(instance);
    uint32_t len = nd_mbase_offset_active_report_retry_cnt()
                   - nd_mbase_offset_active_report_CMDtype()
                   + sizeof(nd_mbase_active_report_retry_cnt(mbase_cb));
    mb_persist_save(instance, nd_mbase_offset_active_report_CMDtype(),
                    (uint8_t *)&nd_mbase_active_report_CMDtype(mbase_cb), len);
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

int64_t nd_mb_cal_active_energy(void *instance, uint8_t fee, uint8_t type)
{
    return Get_Cal_Active_Energy_T(instance, fee, type);
}

int64_t nd_mb_active_energy_tabc(void *instance, uint8_t phase, uint8_t fee,
                                 uint8_t type, uint8_t pn)
{
    return Get_Active_Energy_TABC(instance, phase, fee, type, pn);
}

int32_t nd_mb_get_voltage_battery(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_voltage_battery());
}

int32_t nd_mb_get_esam_chip_abnormal(void *instance)
{
    return nd_wire_status_to_semantic((uint8_t)mb_get8(
        instance, nd_mbase_offset_esam_chip_abnormal()));
}

int32_t nd_mb_get_auth_on(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_AuthOn());
}

int32_t nd_mb_get_term_auth_timeout(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_term_auth_timeout());
}

void nd_mb_set_term_auth_timeout(void *instance, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_term_auth_timeout(), value);
}

int32_t nd_mb_get_infrared_auth_timeout(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_infrared_auth_timeout());
}

int32_t nd_mb_get_factor_mode(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_factor_mode());
}

int32_t nd_mb_get_key_state(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_key_state());
}

void nd_mb_set_backlight_tmr(void *instance, int32_t value)
{
    mb_set16(instance, nd_mbase_offset_BackLightTmr(), value);
}

void nd_mb_set_commdisp_ir485(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_commdisp_ir485(), value);
}

void nd_mb_set_commdisp_plc(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_commdisp_plc(), value);
}

int32_t nd_mb_get_lcd_autodis_keep_sec(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_lcd_autodis_keep_sec());
}

int32_t nd_mb_get_lcd_autodis_list_num(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_lcd_autodis_list_num());
}

int32_t nd_mb_get_power_on_sec_accum(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_power_on_sec_accum());
}

int32_t nd_mb_get_poweron_active_report_dly(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_poweron_active_report_dly());
}

int32_t nd_mb_get_active_report_sec_limit(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_active_report_sec_limit());
}

int32_t nd_mb_get_active_report_cmdtype(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_active_report_CMDtype());
}

void nd_mb_set_active_report_cmdtype(void *instance, int32_t value)
{
    mb_set16(instance, nd_mbase_offset_active_report_CMDtype(), value);
}

int32_t nd_mb_get_report_2015_cache(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_report_2015state_cache());
}

void nd_mb_set_report_2015_cache(void *instance, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_report_2015state_cache(), value);
}

int32_t nd_mb_get_report_2015_mode(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_report_2015mode());
}

int32_t nd_mb_get_report_piid(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_report_piid());
}

void nd_mb_set_report_piid(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_report_piid(), value);
}

int32_t nd_mb_get_power_state(void *instance)
{
    if (nd_mb_mbase(instance) == NULL) {
        return 0;
    }
    return nd_wire_power_to_semantic(
        ((stategrid_context_t *)instance)->ac_power_status);
}

int32_t nd_mb_get_connect_timeout(void *instance, uint16_t channel,
                                  uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_connect_timeout()
                               + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_connect_timeout(void *instance, uint16_t channel,
                               uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_connect_timeout()
                         + ((uint32_t)channel * 2u + client) * 4u, value);
}

int32_t nd_mb_get_esam_connect_timeout(void *instance, uint16_t channel,
                                       uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_esam_connect_timeout()
                               + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_esam_connect_timeout(void *instance, uint16_t channel,
                                    uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_esam_connect_timeout()
                         + ((uint32_t)channel * 2u + client) * 4u, value);
}

int32_t nd_mb_get_connect_status(void *instance, uint16_t channel,
                                 uint16_t client)
{
    return mb_get8(instance, nd_mbase_offset_connect_status()
                               + ((uint32_t)channel * 2u + client));
}

void nd_mb_set_connect_status(void *instance, uint16_t channel,
                              uint16_t client, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_connect_status()
                         + ((uint32_t)channel * 2u + client), value);
}

int32_t nd_mb_get_connect_timeout_cnt(void *instance, uint16_t channel,
                                      uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_connect_timeout_cnt()
                               + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_connect_timeout_cnt(void *instance, uint16_t channel,
                                   uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_connect_timeout_cnt()
                         + ((uint32_t)channel * 2u + client) * 4u, value);
}

int32_t nd_mb_get_current_connect_channel(void *instance, uint16_t client)
{
    return mb_get8(instance, nd_mbase_offset_current_connect_channel()
                               + client);
}

void nd_mb_set_current_connect_channel(void *instance, uint16_t client,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_current_connect_channel() + client, value);
}

void nd_mb_set_clientaddr(void *instance, uint16_t channel, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_clientaddr() + channel, value);
}

int32_t nd_mb_get_report_2015_state(void *instance, uint16_t channel)
{
    return mb_get32(instance, nd_mbase_offset_report_2015state()
                               + (uint32_t)channel * 4u);
}

void nd_mb_set_report_2015_state(void *instance, uint16_t channel,
                                 int32_t value)
{
    mb_set32(instance, nd_mbase_offset_report_2015state()
                         + (uint32_t)channel * 4u, value);
}

int32_t nd_mb_get_active_report_retry_cnt(void *instance, uint16_t type)
{
    return mb_get8(instance, nd_mbase_offset_active_report_retry_cnt()
                               + type);
}

void nd_mb_set_active_report_retry_cnt(void *instance, uint16_t type,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_active_report_retry_cnt() + type, value);
}

int32_t nd_mb_get_active_report_retry_dly(void *instance, uint16_t type)
{
    return mb_get8(instance, nd_mbase_offset_active_report_retry_dly()
                               + type);
}

void nd_mb_set_active_report_retry_dly(void *instance, uint16_t type,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_active_report_retry_dly() + type, value);
}

void nd_mb_get_tsa(void *instance, uint8_t *buf, uint16_t length)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (m != NULL) {
        memcpy(buf, nd_mbase_tsa(m), length);
    }
}

void nd_mb_get_report_random_data(void *instance, uint8_t *buf,
                                  uint16_t length)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (m != NULL) {
        memcpy(buf, nd_mbase_report_random_data(m), length);
    }
}

void nd_mb_do_save_active_report_state(void *instance)
{
    if (nd_mb_mbase(instance) != NULL) {
        nd_mb_save_active_report_state(instance);
    }
}

void nd_mb_do_save_report_2015_state(void *instance)
{
    if (nd_mb_mbase(instance) != NULL) {
        nd_mb_save_report_2015_state(instance);
    }
}
