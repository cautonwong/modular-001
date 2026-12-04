#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "domains/telemetry/events/power_off.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"

#define PHASE_NUM 1   //单相或三相 支持1或3

// 上电运行期间 每秒调用
// 掉电事件 判断:  返回1:记录发生                0:不记录        -1:记录结束


int PowerOff_event_judge(void *instance, void *task, void *mesg)
{
    struct mbase_control_block_t* ctrl_block = ((stategrid_context_t *)instance)->mbase;
    uint16_t RecordId = PowerOffS;

    uint32_t voltages[PHASE_NUM] = {ctrl_block->voltage_ac};
    nd_power_off_rule_t rule = {.debounce_seconds = 4};
    nd_power_off_state_storage_t storage;
nd_power_off_state_t *state = nd_power_off_state_of(&storage);
nd_power_off_state_view_t state_view = {
        .duration = ctrl_block->PowerOffS_duration, .active = (uint8_t)(get_activeflag(instance, RecordId) ? 1 : 0),
        .accumulated_seconds = ctrl_block->PowerOffS_acc_time,
        .accumulated_low_power_seconds = 0,
    };
nd_power_off_state_set(state, &state_view);

    nd_event_transition_t result = nd_power_off_step(state, &rule, voltages, PHASE_NUM,
                                                     ctrl_block->volt_60, 0);
    nd_power_off_state_get(state, &state_view);

    ctrl_block->PowerOffS_duration = state_view.duration;
    ctrl_block->PowerOffS_acc_time = state_view.accumulated_seconds;
    if (result == ND_EVENT_STARTED) {
        set_activeflag(instance, RecordId);
    } else if (result == ND_EVENT_ENDED) {
        clr_activeflag(instance, RecordId);
    }

    if (result != ND_EVENT_NONE) {
        send_event_mesg_pro(instance, task, RecordId, NULL, (int)result);
    }
    return (int)result;
}

//  下电状态 累计时间累加
//  下电状态 每秒调用
void PowerOff_LowPower_pro(void *instance, void *task, void *mesg)
{
    struct mbase_control_block_t* ctrl_block = ((stategrid_context_t *)instance)->mbase;
    uint32_t* accumulate_time = &ctrl_block->PowerOffS_time_low_power_cnt;
    uint16_t RecordId = PowerOffS;

    if (*(&((stategrid_context_t *)instance)->ac_power_off_sec_cnt) == 1) {
        nd_event_duration_storage_t debounce_storage;
        nd_event_duration_t *debounce = nd_event_duration_of(&debounce_storage);
        nd_event_duration_view_t debounce_view = {
            .active = (uint8_t)(get_activeflag(instance, RecordId) ? 1 : 0),
        };
        nd_event_duration_set(debounce, &debounce_view);

        if (nd_event_duration_start(debounce) == ND_EVENT_STARTED) {
            set_activeflag(instance, RecordId);
            ctrl_block->pd_active_flag_update = 0x5A;

            recv_record_process(instance, RecordId, NULL);
        }
    }

    if (true == get_activeflag(instance, RecordId)) {
        (*accumulate_time)++;
    }
}
