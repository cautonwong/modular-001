#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "domains/telemetry/events/neutral_current.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"

// 上电运行期间 每秒的调用
// 零线电流异常事件 判断:  返回1:记录发生                0:不记录        -1:记录结束


int ZeroLineErr_event_judge(void *instance, void *task, void *mesg)
{
    struct mbase_control_block_t* ctrl_block = ((stategrid_context_t *)instance)->mbase;
    uint16_t RecordId = ZeroLineErrS;

    nd_neutral_current_rule_t rule = {
        .minimum_current = ctrl_block->ZeroLineErrS_Current_threshold / 10,
        .rate_threshold = ctrl_block->ZeroLineErrS_rate_threshold,
        .debounce_seconds = ctrl_block->ZeroLineErrS_duration_para,
    };
    nd_neutral_current_state_storage_t storage;
    nd_neutral_current_state_t *state = nd_neutral_current_state_of(&storage);
    nd_neutral_current_state_view_t state_view = {
        .duration = ctrl_block->ZeroLineErrS_duration, .active = (uint8_t)(get_activeflag(instance, RecordId) ? 1 : 0),
        .accumulated_seconds = ctrl_block->ZeroLineErrS_acc_time,
    };
    nd_neutral_current_state_set(state, &state_view);

    nd_event_transition_t result = nd_neutral_current_step(state, &rule,
                                                           ctrl_block->current_l,
                                                           ctrl_block->current_n);
    nd_neutral_current_state_get(state, &state_view);

    ctrl_block->ZeroLineErrS_duration = state_view.duration;
    ctrl_block->ZeroLineErrS_acc_time = state_view.accumulated_seconds;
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
