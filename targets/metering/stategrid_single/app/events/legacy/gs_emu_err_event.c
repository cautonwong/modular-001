#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "port.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "domains/telemetry/events/generic.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"

// 上电运行期间 每秒调用
// 事件 判断:  返回1:记录发生                0:不记录        -1:记录结束


int EmuErr_event_judge(void *instance, void *task, void *mesg)
{
    struct mbase_control_block_t* ctrl_block = ((stategrid_context_t *)instance)->mbase;
    uint16_t RecordId = EmuErrS;

    nd_generic_event_state_storage_t storage;
nd_generic_event_state_t *state = nd_generic_event_state_of(&storage);
nd_generic_event_view_t state_view = {
        .duration = ctrl_block->EmuErrS_duration, .active = (uint8_t)(get_activeflag(instance, RecordId) ? 1 : 0),
        .accumulated_seconds = ctrl_block->EmuErrS_acc_time,
    };
nd_generic_event_set(state, &state_view);
    uint8_t condition = (ctrl_block->EmuErrS_status == ND_WIRE_STATUS_SET);

    nd_event_transition_t result =
        nd_generic_event_step(state, ctrl_block->EmuErrS_duration_para, condition);
    nd_generic_event_get(state, &state_view);

    ctrl_block->EmuErrS_duration = state_view.duration;
    ctrl_block->EmuErrS_acc_time = state_view.accumulated_seconds;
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
