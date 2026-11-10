#include "application/adapters/dl698/meter_base_view.h"

#include <stddef.h>

#include "nidavellir.h"
#include "kernel/legacy_control_block.h"

static struct mbase_control_block_t *mb(struct instance_t *instance)
{
    return (struct mbase_control_block_t *)get_pipeline_ctx(instance,
                                                             pid_meter_base);
}

int nd_mb_valid(struct instance_t *instance)
{
    return mb(instance) != NULL;
}

uint32_t *nd_mb_report_2015_state_ptr(struct instance_t *instance)
{
    return mb(instance)->report_2015state;
}

uint32_t *nd_mb_report_2015_cache_ptr(struct instance_t *instance)
{
    return &mb(instance)->report_2015state_cache;
}

uint16_t *nd_mb_active_report_cmdtype_ptr(struct instance_t *instance)
{
    return &mb(instance)->active_report_CMDtype;
}

uint8_t *nd_mb_active_report_retry_cnt_ptr(struct instance_t *instance)
{
    return mb(instance)->active_report_retry_cnt;
}

uint8_t *nd_mb_active_report_retry_dly_ptr(struct instance_t *instance)
{
    return mb(instance)->active_report_retry_dly;
}

uint8_t *nd_mb_report_piid_ptr(struct instance_t *instance)
{
    return &mb(instance)->report_piid;
}

uint8_t *nd_mb_report_random_data_ptr(struct instance_t *instance)
{
    return mb(instance)->report_random_data;
}

uint8_t *nd_mb_switch_on_success_ptr(struct instance_t *instance)
{
    return &mb(instance)->switch_on_succees;
}

uint8_t *nd_mb_switch_off_success_ptr(struct instance_t *instance)
{
    return &mb(instance)->switch_off_succees;
}

uint8_t *nd_mb_esam_chip_abnormal_ptr(struct instance_t *instance)
{
    return &mb(instance)->esam_chip_abnormal;
}

uint8_t *nd_mb_auth_on_ptr(struct instance_t *instance)
{
    return &mb(instance)->AuthOn;
}

uint32_t *nd_mb_report_2015_mode_ptr(struct instance_t *instance)
{
    return &mb(instance)->report_2015mode;
}

uint8_t *nd_mb_poweron_active_report_dly_ptr(struct instance_t *instance)
{
    return &mb(instance)->poweron_active_report_dly;
}

uint32_t *nd_mb_power_on_sec_accum_ptr(struct instance_t *instance)
{
    return &mb(instance)->power_on_sec_accum;
}

uint16_t *nd_mb_active_report_sec_limit_ptr(struct instance_t *instance)
{
    return &mb(instance)->active_report_sec_limit;
}

uint8_t *nd_mb_key_state_ptr(struct instance_t *instance)
{
    return &mb(instance)->key_state;
}

uint32_t *nd_mb_voltage_battery_ptr(struct instance_t *instance)
{
    return &mb(instance)->voltage_battery;
}

uint8_t *nd_mb_tsa_ptr(struct instance_t *instance)
{
    return mb(instance)->tsa;
}

uint32_t (*nd_mb_connect_timeout_ptr(struct instance_t *instance))[2]
{
    return mb(instance)->connect_timeout;
}

uint32_t (*nd_mb_esam_connect_timeout_ptr(struct instance_t *instance))[2]
{
    return mb(instance)->esam_connect_timeout;
}

uint8_t (*nd_mb_connect_status_ptr(struct instance_t *instance))[2]
{
    return mb(instance)->connect_status;
}

uint32_t (*nd_mb_connect_timeout_cnt_ptr(struct instance_t *instance))[2]
{
    return mb(instance)->connect_timeout_cnt;
}

uint8_t *nd_mb_current_connect_channel_ptr(struct instance_t *instance)
{
    return mb(instance)->current_connect_channel;
}

uint8_t *nd_mb_clientaddr_ptr(struct instance_t *instance)
{
    return mb(instance)->clientaddr;
}

uint32_t *nd_mb_term_auth_timeout_ptr(struct instance_t *instance)
{
    return &mb(instance)->term_auth_timeout;
}

uint32_t *nd_mb_infrared_auth_timeout_ptr(struct instance_t *instance)
{
    return &mb(instance)->infrared_auth_timeout;
}

uint8_t *nd_mb_mac_suspend_state_ptr(struct instance_t *instance)
{
    return &mb(instance)->mac_suspend_state;
}

uint8_t *nd_mb_factor_mode_ptr(struct instance_t *instance)
{
    return &mb(instance)->factor_mode;
}

uint8_t *nd_mb_lcd_autodis_list_num_ptr(struct instance_t *instance)
{
    return &mb(instance)->lcd_autodis_list_num;
}

uint16_t *nd_mb_lcd_autodis_keep_sec_ptr(struct instance_t *instance)
{
    return &mb(instance)->lcd_autodis_keep_sec;
}

uint8_t *nd_mb_commdisp_plc_ptr(struct instance_t *instance)
{
    return &mb(instance)->commdisp_plc;
}

uint8_t *nd_mb_commdisp_ir485_ptr(struct instance_t *instance)
{
    return &mb(instance)->commdisp_ir485;
}

uint16_t *nd_mb_backlight_tmr_ptr(struct instance_t *instance)
{
    return &mb(instance)->BackLightTmr;
}

void nd_mb_save_report_2015_state(struct instance_t *instance)
{
    struct mbase_control_block_t *mbase_cb = mb(instance);
    uint32_t addr = ((uint32_t)RES_DEV_EEPROM << 24)
                    + ((uint32_t)mbase_block_persistent_eprom << 16)
                    + offsetof(struct mbase_control_block_t,
                               report_2015state[0])
                    - offsetof(struct mbase_control_block_t,
                               persistent_section_start);

    nd_set_offset(instance, addr, (uint8_t *)&mbase_cb->report_2015state[0],
                  4 * 4);
}

void nd_mb_save_active_report_state(struct instance_t *instance)
{
    struct mbase_control_block_t *mbase_cb = mb(instance);
    uint32_t addr = ((uint32_t)RES_DEV_EEPROM << 24)
                    + ((uint32_t)mbase_block_persistent_eprom << 16)
                    + offsetof(struct mbase_control_block_t,
                               active_report_CMDtype)
                    - offsetof(struct mbase_control_block_t,
                               persistent_section_start);
    uint32_t len = offsetof(struct mbase_control_block_t,
                            active_report_retry_cnt)
                   - offsetof(struct mbase_control_block_t,
                              active_report_CMDtype)
                   + sizeof(mbase_cb->active_report_retry_cnt);

    nd_set_offset(instance, addr, (uint8_t *)&mbase_cb->active_report_CMDtype,
                  len);
}
