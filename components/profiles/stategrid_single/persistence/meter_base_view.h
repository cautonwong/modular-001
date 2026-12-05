#ifndef ND_TARGET_STATEGRID_PERSISTENCE_METER_BASE_VIEW_H
#define ND_TARGET_STATEGRID_PERSISTENCE_METER_BASE_VIEW_H

#include <stdint.h>

/* The meter-base aggregate is the packed control block. Consumers resolve
 * it once through nd_mb_mbase() and use the nd_mbase_* field views;
 * there is no per-field target accessor layer. */
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/core/ports/meter_base_queries.h"

struct mbase_control_block_t;
struct nd_energy_ledger;

struct mbase_control_block_t *nd_mb_mbase(void *instance);
int nd_mb_valid(void *instance);

/* Persistence offsets for the legacy packed layout. */
uint32_t nd_mb_offset_active_energy_cal_word(void);
uint32_t nd_mb_offset_active_flag(void);
uint32_t nd_mb_offset_active_report_sec_limit(void);
uint32_t nd_mb_offset_baut_plc(void);
uint32_t nd_mb_offset_baut_rs485(void);
uint32_t nd_mb_offset_energy_point(void);
uint32_t nd_mb_offset_factor_mode(void);
uint32_t nd_mb_offset_lcd_12_mean(void);
uint32_t nd_mb_offset_lcd_autodis_keep_sec(void);
uint32_t nd_mb_offset_lcd_autodis_list_num(void);
uint32_t nd_mb_offset_lcd_keydis_keep_sec(void);
uint32_t nd_mb_offset_lcd_keydis_list_num(void);
uint32_t nd_mb_offset_lcd_poweron_all_dis_time(void);
uint32_t nd_mb_offset_limit_t_max(void);
uint32_t nd_mb_offset_limit_t_min(void);
uint32_t nd_mb_offset_meter_no(void);
uint32_t nd_mb_offset_minute_freeze_seq(void);
uint32_t nd_mb_offset_no_filt(void);
uint32_t nd_mb_offset_over_current_duration_para(void);
uint32_t nd_mb_offset_over_current_threshold(void);
uint32_t nd_mb_offset_persistent_section_start(void);
uint32_t nd_mb_offset_power_on_sec_accum(void);
uint32_t nd_mb_offset_power_point(void);
uint32_t nd_mb_offset_record_rollback_flag(void);
uint32_t nd_mb_offset_relay_ctl_mode(void);
uint32_t nd_mb_offset_report_2015mode(void);
uint32_t nd_mb_offset_report_mode_645(void);
uint32_t nd_mb_offset_sta(void);
uint32_t nd_mb_offset_term_auth_timeout(void);
uint32_t nd_mb_offset_tsa(void);
uint32_t nd_mb_offset_v_powerdown_tm(void);
uint32_t nd_mb_offset_zero_line_errs_duration_para(void);

void nd_mb_save_report_2015_state(void *instance);
void nd_mb_save_active_report_state(void *instance);
int64_t nd_mb_cal_active_energy(void *instance, uint8_t fee, uint8_t type);
int64_t nd_mb_active_energy_tabc(void *instance, uint8_t phase,
                               uint8_t fee, uint8_t type, uint8_t pn);
struct nd_energy_ledger *nd_mb_energy_ledger(void *instance);

#endif
