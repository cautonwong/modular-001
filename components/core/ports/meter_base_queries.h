#ifndef ND_CORE_PORTS_METER_BASE_QUERIES_H
#define ND_CORE_PORTS_METER_BASE_QUERIES_H

#include <stdint.h>

/* Consumer-owned meter-base queries. Cardinality 1: the firmware target
 * implements these directly over its product context and host tests link
 * direct fakes. No runtime function-pointer table. */
int nd_mb_get_valid(void *instance);
int32_t nd_mb_get_voltage_battery(void *instance);
int32_t nd_mb_get_esam_chip_abnormal(void *instance);
int32_t nd_mb_get_auth_on(void *instance);
int32_t nd_mb_get_term_auth_timeout(void *instance);
void nd_mb_set_term_auth_timeout(void *instance, int32_t value);
int32_t nd_mb_get_infrared_auth_timeout(void *instance);
int32_t nd_mb_get_factor_mode(void *instance);
int32_t nd_mb_get_mac_suspend_state(void *instance);
int32_t nd_mb_get_key_state(void *instance);
void nd_mb_set_backlight_tmr(void *instance, int32_t value);
void nd_mb_set_commdisp_ir485(void *instance, int32_t value);
void nd_mb_set_commdisp_plc(void *instance, int32_t value);
int32_t nd_mb_get_lcd_autodis_keep_sec(void *instance);
int32_t nd_mb_get_lcd_autodis_list_num(void *instance);
int32_t nd_mb_get_power_on_sec_accum(void *instance);
int32_t nd_mb_get_poweron_active_report_dly(void *instance);
int32_t nd_mb_get_active_report_sec_limit(void *instance);
int32_t nd_mb_get_active_report_cmdtype(void *instance);
void nd_mb_set_active_report_cmdtype(void *instance, int32_t value);
int32_t nd_mb_get_report_2015_cache(void *instance);
void nd_mb_set_report_2015_cache(void *instance, int32_t value);
int32_t nd_mb_get_report_2015_mode(void *instance);
int32_t nd_mb_get_report_piid(void *instance);
void nd_mb_set_report_piid(void *instance, int32_t value);
int32_t nd_mb_get_power_state(void *instance);
int32_t nd_mb_get_connect_timeout(void *instance, uint16_t channel, uint16_t client);
void nd_mb_set_connect_timeout(void *instance, uint16_t channel, uint16_t client, int32_t value);
int32_t nd_mb_get_esam_connect_timeout(void *instance, uint16_t channel, uint16_t client);
void nd_mb_set_esam_connect_timeout(void *instance, uint16_t channel, uint16_t client, int32_t value);
int32_t nd_mb_get_connect_status(void *instance, uint16_t channel, uint16_t client);
void nd_mb_set_connect_status(void *instance, uint16_t channel, uint16_t client, int32_t value);
int32_t nd_mb_get_connect_timeout_cnt(void *instance, uint16_t channel, uint16_t client);
void nd_mb_set_connect_timeout_cnt(void *instance, uint16_t channel, uint16_t client, int32_t value);
int32_t nd_mb_get_current_connect_channel(void *instance, uint16_t client);
void nd_mb_set_current_connect_channel(void *instance, uint16_t client, int32_t value);
int32_t nd_mb_get_clientaddr(void *instance, uint16_t channel);
void nd_mb_set_clientaddr(void *instance, uint16_t channel, int32_t value);
int32_t nd_mb_get_report_2015_state(void *instance, uint16_t channel);
void nd_mb_set_report_2015_state(void *instance, uint16_t channel, int32_t value);
int32_t nd_mb_get_active_report_retry_cnt(void *instance, uint16_t type);
void nd_mb_set_active_report_retry_cnt(void *instance, uint16_t type, int32_t value);
int32_t nd_mb_get_active_report_retry_dly(void *instance, uint16_t type);
void nd_mb_set_active_report_retry_dly(void *instance, uint16_t type, int32_t value);
void nd_mb_get_tsa(void *instance, uint8_t *buf, uint16_t length);
void nd_mb_get_report_random_data(void *instance, uint8_t *buf, uint16_t length);
void nd_mb_do_save_active_report_state(void *instance);
void nd_mb_do_save_report_2015_state(void *instance);

/* Direct row accessors for the 698 session tables; the protocol reads one
 * client row. The target and the host fake implement them. */
uint32_t (*nd_mb_connect_timeout_ptr(void *instance))[2];
uint8_t (*nd_mb_connect_status_ptr(void *instance))[2];

#endif
