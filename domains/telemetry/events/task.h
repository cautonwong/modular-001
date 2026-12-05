#ifndef ND_DOMAIN_EVENTS_TASK_H
#define ND_DOMAIN_EVENTS_TASK_H

#include <stdint.h>
#include <time.h>

#include "domains/common/calendar.h"

/*
 * Product event task: per-second event judging, record write/clear and the
 * power-on/power-down resume path. The task owns only the transient state
 * machines; the packed meter-base aggregate and the persistence log stay
 * behind the consumer port below, implemented by the product profile.
 *
 * Storage is caller-owned so the composition root decides its lifetime and
 * no shared mutable global is introduced.
 */
typedef struct nd_event_task nd_event_task_t;

#define ND_EVENT_TASK_STORAGE_BYTES 256u
typedef union {
    uint8_t bytes[ND_EVENT_TASK_STORAGE_BYTES];
    uint64_t align;
} nd_event_task_storage_t;

static inline nd_event_task_t *
nd_event_task_of(nd_event_task_storage_t *storage)
{
    return (nd_event_task_t *)(void *)storage;
}

static inline const nd_event_task_t *
nd_event_task_of_const(const nd_event_task_storage_t *storage)
{
    return (const nd_event_task_t *)(const void *)storage;
}

/* Semantic snapshot of the meter fields the task judges. The profile fills
 * and stores this view; the task never sees the packed control block. */
typedef struct {
    nd_datetime_t now;
    const struct tm *legacy_now;

    uint32_t over_current_threshold;
    uint8_t over_current_duration_para;
    uint8_t over_current_status;
    uint8_t over_current_duration;
    uint32_t over_current_acc_time;

    uint32_t power_off_threshold_mv;
    uint8_t power_off_duration;
    uint32_t power_off_acc_time;
    uint32_t power_off_low_seconds;
    uint8_t power_off_status;

    uint8_t cover_duration_para;
    uint8_t cover_status;
    uint8_t cover_duration;
    uint32_t cover_acc_time;
    uint32_t cover_low_seconds;
    uint8_t cover_end_record;
    uint8_t active_flag_update;

    uint8_t switch_err_duration_para;
    uint8_t switch_err_status;
    uint8_t switch_err_duration;
    uint32_t switch_err_acc_time;
    uint8_t relayerr_record;

    uint8_t power_abnormal_status;
    uint8_t power_abnormal_duration;
    uint32_t power_abnormal_acc_time;
    uint32_t power_abnormal_low_seconds;
    uint8_t power_abnormal_tick;

    uint8_t neutral_duration_para;
    uint32_t neutral_minimum_current;
    uint16_t neutral_rate_threshold;
    uint8_t neutral_status;
    uint8_t neutral_duration;
    uint32_t neutral_acc_time;

    uint8_t emu_duration_para;
    uint8_t emu_status;
    uint8_t emu_duration;
    uint32_t emu_acc_time;

    uint8_t rtc_duration_para;
    uint8_t rtc_status;
    uint8_t rtc_duration;

    uint32_t voltage_ac;
    uint32_t volt_60;
    int32_t current_l;
    int32_t current_n;

    uint8_t mac_error_count;
    uint8_t mac_suspended;
    uint8_t mac_suspend_date[3];
    uint8_t password_error_count;

    uint8_t meter_wr_set_time;
    uint16_t meter_type;
    uint8_t factor_mode;
    uint8_t first_mbill_day;
    uint8_t reset_flag;
    uint8_t ac_power_status;
    uint32_t ac_power_off_seconds;
} nd_event_task_view_t;

/* --- consumer port, implemented by the product profile ------------------ */

const struct tm *nd_sg_event_time(void *instance);
void nd_sg_event_view_get(void *instance, nd_event_task_view_t *view);
void nd_sg_event_view_set(void *instance, const nd_event_task_view_t *view);

uint8_t nd_sg_event_active_get(void *instance, uint16_t record_id);
void nd_sg_event_active_set(void *instance, uint16_t record_id, uint8_t active);
void nd_sg_event_duration_clear(void *instance, uint16_t record_id);

void nd_sg_event_send(void *instance, uint16_t record_id, int mode);
void nd_sg_event_record(void *instance, uint16_t record_id, uint8_t *payload,
                        int mode);
int nd_sg_event_record_write(void *instance, uint16_t record_id,
                             uint8_t *payload);
int nd_sg_event_report_poll(void *instance);
int nd_sg_event_report_state_clear(void *instance);
int nd_sg_event_active_report_clear(void *instance);
int nd_sg_event_close_payload(void *instance, const struct tm *when,
                              uint8_t *out, uint16_t capacity);

int nd_sg_event_record_mode(void *instance, uint16_t record_id, uint8_t *mode);
int nd_sg_event_record_slot(void *instance, uint16_t record_id,
                            uint32_t *save_index);
int nd_sg_event_record_id_from_oad(void *instance, uint32_t oad,
                                   uint16_t *record_id);
int nd_sg_event_clear_info(void *instance, uint16_t record_id,
                           uint32_t *save_index, uint32_t *sequence_index,
                           uint32_t **acc_time, uint8_t *event_class);
int nd_sg_event_read_capture(void *instance, uint16_t record_id, uint8_t mode,
                             const uint8_t *payload, uint8_t *out,
                             uint16_t capacity);
int nd_sg_event_sequence_next(void *instance, uint16_t record_id, uint8_t *out);
int nd_sg_event_report_committed(void *instance, uint16_t record_id);
int nd_sg_event_report_switch_cleared(void *instance, uint16_t record_id);

void nd_sg_event_log_clean(void *instance, uint32_t save_index);
int nd_sg_event_log_append(void *instance, uint32_t save_index,
                           uint8_t *buf, uint16_t length);
int nd_sg_event_log_append_revise(void *instance, uint32_t save_index,
                                  uint8_t *buf, int mode, uint16_t length);

void nd_sg_event_param_get(void *instance, uint16_t key, uint8_t *buf,
                           uint16_t length);
void nd_sg_event_param_set(void *instance, uint16_t key, const uint8_t *buf,
                           uint16_t length);
void nd_sg_event_sequence_clear(void *instance, uint32_t sequence_index);

void nd_sg_event_program_clear(void *instance, uint8_t list);
void nd_sg_event_program_add(void *instance, uint8_t list, uint32_t oad,
                             uint8_t tag);
uint8_t nd_sg_event_program_first(void *instance);
uint8_t nd_sg_event_program_sets_time(uint32_t oad, uint8_t list);

void nd_sg_event_mac_reset(void *instance);
void nd_sg_event_energy_clear_month(void *instance);
void nd_sg_event_meter_clear(void *instance);

/* Persistence parameter keys the task addresses semantically. */
enum {
    ND_SG_PARAM_LAST_BILL_TIME = 1,
    ND_SG_PARAM_LAST_DAY_FREEZE,
    ND_SG_PARAM_LAST_BROADCAST_ERR,
    ND_SG_PARAM_BATTERY_TIME,
    ND_SG_PARAM_POWERDOWN_TIME,
};

void nd_sg_event_program_record(void *instance, uint8_t list, uint32_t oad,
                                uint8_t tag);
void nd_sg_event_mac_add(void *instance);
void nd_sg_event_mac_second(void *instance);
void nd_sg_event_battery_save(void *instance);
int nd_sg_event_rtc_check(void *instance);
void nd_sg_event_powerdown_write(void *instance);
void nd_sg_event_powerdown_update(void *instance);
void nd_sg_event_time_advance(void *instance);
void nd_sg_event_meter_clear_support(void *instance);

/* --- task entry points -------------------------------------------------- */

void nd_event_task_init(nd_event_task_t *task);

/* One per-second pass in run mode. */
void nd_event_task_on_second(nd_event_task_t *task, void *instance);

/* Power-down path, one per-second pass. */
void nd_event_task_on_low_power(nd_event_task_t *task, void *instance);

/* Power-on recovery: close pending events and fold low-power accumulators. */
void nd_event_task_on_power_on(nd_event_task_t *task, void *instance);

/* Record paths shared with the protocol handlers. */
void nd_event_task_record_event(nd_event_task_t *task, void *instance,
                                uint16_t record_id, uint8_t *payload,
                                int mode);
int nd_event_task_record_write(nd_event_task_t *task, void *instance,
                               uint16_t record_id, uint8_t *payload);
void nd_event_task_send(nd_event_task_t *task, void *instance,
                        uint16_t record_id, int mode);
int nd_event_task_clear_record(nd_event_task_t *task, void *instance,
                               uint32_t oad);
int nd_event_task_clear_events(nd_event_task_t *task, void *instance);
int nd_event_task_clear_freezes(nd_event_task_t *task, void *instance);
int nd_event_task_clear_meter(nd_event_task_t *task, void *instance);
void nd_event_task_modify_capture(nd_event_task_t *task, void *instance,
                                  uint32_t oad);
void nd_event_task_sync_record(nd_event_task_t *task, void *instance,
                               uint16_t record_id);

/* Program-list and clock-battery helpers used by protocol and boot paths. */
void nd_event_task_program_record(nd_event_task_t *task, void *instance,
                                  uint8_t list, uint32_t oad, uint8_t tag);
void nd_event_task_save_battery_time(nd_event_task_t *task, void *instance);
int nd_event_task_rtc_check(nd_event_task_t *task, void *instance);
void nd_event_task_write_powerdown(nd_event_task_t *task, void *instance);
void nd_event_task_update_powerdown(nd_event_task_t *task, void *instance);
void nd_event_task_rtc_second(nd_event_task_t *task, void *instance);

#endif /* ND_DOMAIN_EVENTS_TASK_H */
