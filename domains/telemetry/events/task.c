#include "domains/telemetry/events/task.h"

#include <string.h>

#include "domains/telemetry/events/cover_open.h"
#include "domains/telemetry/events/duration.h"
#include "domains/telemetry/events/generic.h"
#include "domains/telemetry/events/mac_suspend.h"
#include "domains/telemetry/events/neutral_current.h"
#include "domains/telemetry/events/over_current.h"
#include "domains/telemetry/events/power_event.h"
#include "domains/telemetry/events/power_off.h"
#include "domains/telemetry/events/rtc.h"
#include "domains/telemetry/events/switch_err.h"

#define ND_EVENT_COVER_DEBOUNCE 2u
#define ND_EVENT_POWER_OFF_DEBOUNCE 4u
#define ND_EVENT_SWITCH_DEBOUNCE 3u
#define ND_EVENT_MAC_LIMIT 200u
#define ND_EVENT_STATUS_SET 0xAAu
#define ND_EVENT_MODE_START 10u
#define ND_EVENT_MODE_END 11u
#define ND_EVENT_RECORD_CAPACITY 400u
#define ND_EVENT_CAPTURE_MAX 50u

struct nd_event_task {
    uint8_t reserved;
};

_Static_assert(sizeof(struct nd_event_task) <= ND_EVENT_TASK_STORAGE_BYTES,
               "nd_event_task_storage_t is too small");
_Static_assert(_Alignof(struct nd_event_task)
                   <= _Alignof(nd_event_task_storage_t),
               "nd_event_task_storage_t is under-aligned");

static void datetime_from_tm(const struct tm *in, nd_datetime_t *out)
{
    out->second = (uint8_t)in->tm_sec;
    out->minute = (uint8_t)in->tm_min;
    out->hour = (uint8_t)in->tm_hour;
    out->day = (uint8_t)in->tm_mday;
    out->month = (uint8_t)(in->tm_mon + 1);
    out->year = (uint16_t)(in->tm_year + 1900);
}

void nd_event_task_init(nd_event_task_t *task)
{
    if (task != NULL) {
        memset(task, 0, sizeof(*task));
    }
}

static void event_apply(nd_event_task_t *task, void *instance,
                        nd_event_task_view_t *view, uint16_t record_id,
                        nd_event_transition_t transition)
{
    (void)task;
    if (transition == ND_EVENT_STARTED) {
        nd_sg_event_active_set(instance, record_id, 1);
    } else if (transition == ND_EVENT_ENDED) {
        nd_sg_event_active_set(instance, record_id, 0);
    }
    if (transition != ND_EVENT_NONE) {
        nd_sg_event_send(instance, record_id, (int)transition);
    }
    (void)view;
}

static void judge_over_current(void *instance, nd_event_task_view_t *view)
{
    nd_over_current_rule_t rule = {
        .threshold = view->over_current_threshold / 10u,
        .debounce_seconds = view->over_current_duration_para,
    };
    nd_over_current_state_storage_t storage;
    nd_over_current_state_t *state = nd_over_current_state_of(&storage);
    nd_over_current_state_view_t state_view = {
        .duration = view->over_current_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, OverCurrentAS)
                            ? 1u : 0u),
        .accumulated_seconds = view->over_current_acc_time,
    };

    nd_over_current_state_set(state, &state_view);
    nd_event_transition_t transition =
        nd_over_current_step(state, &rule, view->current_l);
    nd_over_current_state_get(state, &state_view);
    view->over_current_duration = state_view.duration;
    view->over_current_acc_time = state_view.accumulated_seconds;
    event_apply(NULL, instance, view, OverCurrentAS, transition);
}

static void judge_power_off(void *instance, nd_event_task_view_t *view)
{
    uint32_t voltages[1] = { view->voltage_ac };
    nd_power_off_rule_t rule = { .debounce_seconds = ND_EVENT_POWER_OFF_DEBOUNCE };
    nd_power_off_state_storage_t storage;
    nd_power_off_state_t *state = nd_power_off_state_of(&storage);
    nd_power_off_state_view_t state_view = {
        .duration = view->power_off_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, PowerOffS) ? 1u : 0u),
        .accumulated_seconds = view->power_off_acc_time,
        .accumulated_low_power_seconds = 0,
    };

    nd_power_off_state_set(state, &state_view);
    nd_event_transition_t transition = nd_power_off_step(
        state, &rule, voltages, 1, view->volt_60, 0);
    nd_power_off_state_get(state, &state_view);
    view->power_off_duration = state_view.duration;
    view->power_off_acc_time = state_view.accumulated_seconds;
    event_apply(NULL, instance, view, PowerOffS, transition);
}

static void judge_switch_err(void *instance, nd_event_task_view_t *view)
{
    nd_switch_err_state_storage_t storage;
    nd_switch_err_state_t *state = nd_switch_err_state_of(&storage);
    nd_switch_err_state_view_t state_view = {
        .duration = view->switch_err_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, SwitchErrS) ? 1u : 0u),
        .accumulated_seconds = view->switch_err_acc_time,
    };

    nd_switch_err_state_set(state, &state_view);
    nd_event_transition_t transition = nd_switch_err_step(
        state, ND_EVENT_SWITCH_DEBOUNCE, view->switch_err_flag,
        view->relayerr_record != 0x5Au);
    nd_switch_err_state_get(state, &state_view);
    view->switch_err_duration = state_view.duration;
    view->switch_err_acc_time = state_view.accumulated_seconds;
    if (transition != ND_EVENT_NONE) {
        view->relayerr_record = 0;
    }
    event_apply(NULL, instance, view, SwitchErrS, transition);
}

static void judge_neutral(void *instance, nd_event_task_view_t *view)
{
    nd_neutral_current_rule_t rule = {
        .minimum_current = view->neutral_minimum_current / 10u,
        .rate_threshold = view->neutral_rate_threshold,
        .debounce_seconds = view->neutral_duration_para,
    };
    nd_neutral_current_state_storage_t storage;
    nd_neutral_current_state_t *state = nd_neutral_current_state_of(&storage);
    nd_neutral_current_state_view_t state_view = {
        .duration = view->neutral_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, ZeroLineErrS) ? 1u : 0u),
        .accumulated_seconds = view->neutral_acc_time,
    };

    nd_neutral_current_state_set(state, &state_view);
    nd_event_transition_t transition = nd_neutral_current_step(
        state, &rule, view->current_l, view->current_n);
    nd_neutral_current_state_get(state, &state_view);
    view->neutral_duration = state_view.duration;
    view->neutral_acc_time = state_view.accumulated_seconds;
    event_apply(NULL, instance, view, ZeroLineErrS, transition);
}

static void judge_cover(void *instance, nd_event_task_view_t *view)
{
    nd_cover_open_rule_t rule = { .debounce_seconds = ND_EVENT_COVER_DEBOUNCE };
    nd_cover_open_state_storage_t storage;
    nd_cover_open_state_t *state = nd_cover_open_state_of(&storage);
    nd_cover_open_state_view_t state_view = {
        .duration = view->cover_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, CoverOpenS) ? 1u : 0u),
        .accumulated_seconds = view->cover_acc_time,
        .accumulated_low_power_seconds = 0,
    };

    nd_cover_open_state_set(state, &state_view);
    nd_event_transition_t transition = nd_cover_open_step(
        state, &rule, view->cover_open, 0);
    nd_cover_open_state_get(state, &state_view);
    view->cover_duration = state_view.duration;
    view->cover_acc_time = state_view.accumulated_seconds;
    event_apply(NULL, instance, view, CoverOpenS, transition);
}

static void judge_rtc(void *instance, nd_event_task_view_t *view)
{
    nd_event_duration_storage_t storage;
    nd_event_duration_t *state = nd_event_duration_of(&storage);
    nd_event_duration_view_t state_view = {
        .duration = view->rtc_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, RTCErrS) ? 1u : 0u),
    };

    nd_event_duration_set(state, &state_view);
    nd_event_transition_t transition =
        nd_event_duration_step(state, 0, view->rtc_condition);
    nd_event_duration_get(state, &state_view);
    view->rtc_duration = state_view.duration;
    event_apply(NULL, instance, view, RTCErrS, transition);
}

static void judge_emu(void *instance, nd_event_task_view_t *view)
{
    nd_generic_event_state_storage_t storage;
    nd_generic_event_state_t *state = nd_generic_event_state_of(&storage);
    nd_generic_event_view_t state_view = {
        .duration = view->emu_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, EmuErrS) ? 1u : 0u),
        .accumulated_seconds = view->emu_acc_time,
    };

    nd_generic_event_set(state, &state_view);
    nd_event_transition_t transition =
        nd_generic_event_step(state, view->emu_duration_para,
                              view->emu_condition);
    nd_generic_event_get(state, &state_view);
    view->emu_duration = state_view.duration;
    view->emu_acc_time = state_view.accumulated_seconds;
    event_apply(NULL, instance, view, EmuErrS, transition);
}

void nd_event_task_on_second(nd_event_task_t *task, void *instance)
{
    nd_event_task_view_t view;
    const struct tm *now;

    if (task == NULL || instance == NULL) {
        return;
    }
    now = nd_sg_event_time(instance);
    if (now == NULL) {
        return;
    }
    nd_sg_event_view_get(instance, &view);
    datetime_from_tm(now, &view.now);

    judge_over_current(instance, &view);
    judge_power_off(instance, &view);
    judge_switch_err(instance, &view);
    judge_neutral(instance, &view);
    judge_cover(instance, &view);
    judge_rtc(instance, &view);
    judge_emu(instance, &view);

    nd_sg_event_view_set(instance, &view);
    (void)nd_sg_event_report_poll(instance);
}

static void low_power_power_off(void *instance, nd_event_task_view_t *view)
{
    if (view->ac_power_off_seconds == 1u) {
        nd_event_duration_storage_t storage;
        nd_event_duration_t *state = nd_event_duration_of(&storage);
        nd_event_duration_view_t state_view = {
            .active = (uint8_t)(nd_sg_event_active_get(instance, PowerOffS)
                                ? 1u : 0u),
        };

        nd_event_duration_set(state, &state_view);
        if (nd_event_duration_start(state) == ND_EVENT_STARTED) {
            nd_sg_event_active_set(instance, PowerOffS, 1);
            view->active_flag_update = 0x5A;
            (void)nd_sg_event_record_write(instance, PowerOffS, NULL);
        }
    }
    if (nd_sg_event_active_get(instance, PowerOffS)) {
        view->power_off_low_seconds++;
    }
}

static void low_power_power_abnormal(void *instance,
                                     nd_event_task_view_t *view)
{
    if (nd_sg_event_active_get(instance, PowerAbnormalS)) {
        view->power_abnormal_low_seconds++;
        return;
    }
    if (view->power_abnormal_tick != 5u) {
        return;
    }
    if (!view->power_abnormal_condition) {
        return;
    }
    nd_event_duration_storage_t storage;
    nd_event_duration_t *state = nd_event_duration_of(&storage);
    nd_event_duration_view_t state_view = { 0 };

    nd_event_duration_set(state, &state_view);
    if (nd_event_duration_start(state) == ND_EVENT_STARTED) {
        nd_sg_event_active_set(instance, PowerAbnormalS, 1);
        view->active_flag_update = 0x5A;
        (void)nd_sg_event_record_write(instance, PowerAbnormalS, NULL);
        view->power_abnormal_low_seconds++;
    }
}

static void low_power_cover(void *instance, nd_event_task_view_t *view)
{
    if (view->cover_end_record == 0x5Au) {
        return;
    }
    nd_cover_open_rule_t rule = { .debounce_seconds = ND_EVENT_COVER_DEBOUNCE };
    nd_cover_open_state_storage_t storage;
    nd_cover_open_state_t *state = nd_cover_open_state_of(&storage);
    nd_cover_open_state_view_t state_view = {
        .duration = view->cover_duration,
        .active = (uint8_t)(nd_sg_event_active_get(instance, CoverOpenS) ? 1u : 0u),
        .accumulated_seconds = 0,
        .accumulated_low_power_seconds = view->cover_low_seconds,
    };

    nd_cover_open_state_set(state, &state_view);
    nd_event_transition_t transition =
        nd_cover_open_step(state, &rule, view->cover_open, 1);
    nd_cover_open_state_get(state, &state_view);
    view->cover_duration = state_view.duration;
    view->cover_low_seconds = state_view.accumulated_low_power_seconds;
    if (transition == ND_EVENT_STARTED) {
        nd_sg_event_active_set(instance, CoverOpenS, 1);
        view->active_flag_update = 0x5A;
        (void)nd_sg_event_record_write(instance, CoverOpenS, NULL);
    } else if (transition == ND_EVENT_ENDED) {
        nd_sg_event_active_set(instance, CoverOpenS, 0);
        view->cover_end_record = 0x5A;
        view->active_flag_update = 0x5A;
        (void)nd_sg_event_record_write(instance, CoverOpenS + 1, NULL);
    }
}

void nd_event_task_on_low_power(nd_event_task_t *task, void *instance)
{
    nd_event_task_view_t view;

    if (task == NULL || instance == NULL) {
        return;
    }
    nd_sg_event_view_get(instance, &view);
    view.active_flag_update = 0;

    low_power_power_off(instance, &view);
    low_power_power_abnormal(instance, &view);
    low_power_cover(instance, &view);

    nd_sg_event_view_set(instance, &view);
    if (view.active_flag_update == 0x5Au) {
        nd_sg_event_active_flags_persist(instance);
    }
}

typedef struct {
    uint16_t id;
    uint8_t uses_poweron;
} close_event_t;

static const close_event_t power_grid_close_ids[] = {
    { OverCurrentAS, 0 },
    { SwitchErrS, 0 },
    { EmuErrS, 0 },
    { ZeroLineErrS, 0 },
    { PowerAbnormalS, 1 },
};

void nd_event_task_on_power_on(nd_event_task_t *task, void *instance)
{
    uint8_t payload[20] = { 0 };
    nd_event_task_view_t view;
    uint32_t save_index;
    uint8_t i;

    if (task == NULL || instance == NULL) {
        return;
    }
    (void)nd_sg_event_active_report_clear(instance);
    nd_sg_event_view_get(instance, &view);

    for (i = 0; i < sizeof(power_grid_close_ids) / sizeof(power_grid_close_ids[0]);
         i++) {
        uint16_t record_id = power_grid_close_ids[i].id;
        const struct tm *when = power_grid_close_ids[i].uses_poweron
            ? view.legacy_now : &view.powerdown_tm;

        if (nd_sg_event_record_slot(instance, record_id, &save_index) < 0) {
            continue;
        }
        if (!nd_sg_event_active_get(instance, record_id)) {
            continue;
        }
        if (nd_sg_event_close_payload(instance, when, payload,
                                      sizeof(payload)) < 0) {
            continue;
        }
        nd_sg_event_active_set(instance, record_id, 0);
        nd_sg_event_duration_clear(instance, record_id);
        (void)nd_sg_event_record_write(instance, (uint16_t)(record_id + 1),
                                       payload);
    }

    nd_event_power_resume_state_storage_t storage;
    nd_event_power_resume_state_t *resume =
        nd_event_power_resume_state_of(&storage);
    nd_event_power_resume_view_t resume_view = {
        .power_off_acc = view.power_off_acc_time,
        .power_off_low = view.power_off_low_seconds,
        .cover_open_acc = view.cover_acc_time,
        .cover_open_low = view.cover_low_seconds,
        .power_abnormal_acc = view.power_abnormal_acc_time,
        .power_abnormal_low = view.power_abnormal_low_seconds,
    };

    nd_event_power_resume_set(resume, &resume_view);
    nd_event_power_resume(resume);
    nd_event_power_resume_get(resume, &resume_view);
    view.power_off_acc_time = resume_view.power_off_acc;
    view.cover_acc_time = resume_view.cover_open_acc;
    view.power_abnormal_acc_time = resume_view.power_abnormal_acc;
    view.power_off_low_seconds = resume_view.power_off_low;
    view.cover_low_seconds = resume_view.cover_open_low;
    view.power_abnormal_low_seconds = resume_view.power_abnormal_low;
    nd_sg_event_view_set(instance, &view);
}
