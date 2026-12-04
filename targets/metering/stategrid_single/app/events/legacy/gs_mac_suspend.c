#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "port.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "domains/telemetry/events/mac_suspend.h"

static nd_mac_suspend_state_storage_t sec_state;

static void now_datetime(void *instance, nd_datetime_t *now)
{
    now->second = (uint8_t)(&((stategrid_context_t *)instance)->time)->tm_sec;
    now->minute = (uint8_t)(&((stategrid_context_t *)instance)->time)->tm_min;
    now->hour = (uint8_t)(&((stategrid_context_t *)instance)->time)->tm_hour;
    now->day = (uint8_t)(&((stategrid_context_t *)instance)->time)->tm_mday;
    now->month = (uint8_t)((&((stategrid_context_t *)instance)->time)->tm_mon + 1);
    now->year = (uint16_t)((&((stategrid_context_t *)instance)->time)->tm_year + 1900);
}

static void state_from_mbase(struct mbase_control_block_t *mbase_cb,
                             nd_mac_suspend_state_t *state)
{
    nd_mac_suspend_state_view_t view = {0};
    view.error_count = nd_mbase_mac_err_cnt(mbase_cb);
    view.suspended = nd_mbase_mac_suspend_state(mbase_cb);
    view.suspend_date_set = nd_mbase_mac_suspend_date(mbase_cb)[0] != 0;
    view.suspend_day = nd_mbase_mac_suspend_date(mbase_cb)[0];
    view.suspend_month = nd_mbase_mac_suspend_date(mbase_cb)[1];
    view.suspend_year =
        (uint16_t)(nd_mbase_mac_suspend_date(mbase_cb)[2] + 1900);
    nd_mac_suspend_state_set(state, &view);
}

static void state_to_mbase(struct mbase_control_block_t *mbase_cb,
                           const nd_mac_suspend_state_t *state)
{
    nd_mac_suspend_state_view_t view;
    nd_mac_suspend_state_get(state, &view);
    nd_mbase_mac_err_cnt(mbase_cb) = (uint8_t)view.error_count;
    nd_mbase_mac_suspend_state(mbase_cb) = view.suspended;
    if (view.suspend_date_set) {
        nd_mbase_mac_suspend_date(mbase_cb)[0] = view.suspend_day;
        nd_mbase_mac_suspend_date(mbase_cb)[1] = view.suspend_month;
        nd_mbase_mac_suspend_date(mbase_cb)[2] =
            (uint8_t)(view.suspend_year - 1900);
    }
}

void mac_err_cnt_add(void *instance)
{
    struct mbase_control_block_t* mbase_cb = ((stategrid_context_t *)instance)->mbase;
    nd_mac_suspend_state_storage_t storage = {0};
    nd_mac_suspend_state_t *state = nd_mac_suspend_state_of(&storage);
    nd_datetime_t now;

    now_datetime(instance, &now);
    state_from_mbase(mbase_cb, state);
    nd_mac_suspend_add(state, 200, &now);
    state_to_mbase(mbase_cb, state);
}


void mac_suspend_reset(void *instance)
{
    struct mbase_control_block_t* mbase_cb = ((stategrid_context_t *)instance)->mbase;

    nd_mbase_mac_suspend_state(mbase_cb) = false;
    nd_mbase_mac_suspend_date(mbase_cb)[0] = 0;
    nd_mbase_mac_suspend_date(mbase_cb)[1] = 0;
    nd_mbase_mac_suspend_date(mbase_cb)[2] = 0;
    nd_mbase_mac_err_cnt(mbase_cb) = 0;
    nd_mac_suspend_state_t *sec_state_handle =
        nd_mac_suspend_state_of(&sec_state);
    nd_mac_suspend_state_view_t view;
    nd_mac_suspend_state_get(sec_state_handle, &view);
    view.error_count = 0;
    view.suspended = 0;
    view.suspend_date_set = 0;
    nd_mac_suspend_state_set(sec_state_handle, &view);
}


void mac_suspend_sec_pro(void *instance, void *task)
{
    struct mbase_control_block_t* mbase_cb = ((stategrid_context_t *)instance)->mbase;
    nd_datetime_t now;

    nd_mac_suspend_state_t *sec_state_handle =
        nd_mac_suspend_state_of(&sec_state);
    now_datetime(instance, &now);
    state_from_mbase(mbase_cb, sec_state_handle);
    if (nd_mac_suspend_step(sec_state_handle, 200, &now)) {
        nd_mbase_password_err_cnt(mbase_cb) = 0;
    }
    state_to_mbase(mbase_cb, sec_state_handle);
}
