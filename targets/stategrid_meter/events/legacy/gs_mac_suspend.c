#include "nidavellir.h"
#include "kernel/legacy_control_block.h"
#include "domain/events/mac_suspend.h"

static nd_mac_suspend_state_t sec_state;

static void now_datetime(struct instance_t *instance, nd_datetime_t *now)
{
    now->second = (uint8_t)instance->time.tm_sec;
    now->minute = (uint8_t)instance->time.tm_min;
    now->hour = (uint8_t)instance->time.tm_hour;
    now->day = (uint8_t)instance->time.tm_mday;
    now->month = (uint8_t)(instance->time.tm_mon + 1);
    now->year = (uint16_t)(instance->time.tm_year + 1900);
}

static void state_from_mbase(struct mbase_control_block_t *mbase_cb,
                             nd_mac_suspend_state_t *state)
{
    state->error_count = mbase_cb->mac_err_cnt;
    state->suspended = mbase_cb->mac_suspend_state;
    state->suspend_date_set = mbase_cb->mac_suspend_date[0] != 0;
    state->suspend_day = mbase_cb->mac_suspend_date[0];
    state->suspend_month = mbase_cb->mac_suspend_date[1];
    state->suspend_year = (uint16_t)(mbase_cb->mac_suspend_date[2] + 1900);
}

static void state_to_mbase(struct mbase_control_block_t *mbase_cb,
                           const nd_mac_suspend_state_t *state)
{
    mbase_cb->mac_err_cnt = (uint8_t)state->error_count;
    mbase_cb->mac_suspend_state = state->suspended;
    if (state->suspend_date_set) {
        mbase_cb->mac_suspend_date[0] = state->suspend_day;
        mbase_cb->mac_suspend_date[1] = state->suspend_month;
        mbase_cb->mac_suspend_date[2] = (uint8_t)(state->suspend_year - 1900);
    }
}

void mac_err_cnt_add(struct instance_t* instance)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    nd_mac_suspend_state_t state = {0};
    nd_datetime_t now;

    now_datetime(instance, &now);
    state_from_mbase(mbase_cb, &state);
    nd_mac_suspend_add(&state, 200, &now);
    state_to_mbase(mbase_cb, &state);
}


void mac_suspend_reset(struct instance_t* instance)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);

    mbase_cb->mac_suspend_state = false;
    mbase_cb->mac_suspend_date[0] = 0;
    mbase_cb->mac_suspend_date[1] = 0;
    mbase_cb->mac_suspend_date[2] = 0;
    mbase_cb->mac_err_cnt = 0;
    sec_state.error_count = 0;
    sec_state.suspended = 0;
    sec_state.suspend_date_set = 0;
}


void mac_suspend_sec_pro(struct instance_t* instance, struct pipeline_t* task)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    nd_datetime_t now;

    now_datetime(instance, &now);
    state_from_mbase(mbase_cb, &sec_state);
    if (nd_mac_suspend_step(&sec_state, 200, &now)) {
        mbase_cb->password_err_cnt = 0;
    }
    state_to_mbase(mbase_cb, &sec_state);
}
