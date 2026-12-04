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
// 电源异常事件 判断:  返回1:记录发生                0:不记录        -1:记录结束


int PowerAbnormal_event_judge(void *instance, void *task, void *mesg)
{
    struct mbase_control_block_t* ctrl_block = ((stategrid_context_t *)instance)->mbase;
    uint16_t RecordId = PowerAbnormalS;

    nd_generic_event_state_storage_t storage;
    nd_generic_event_state_t *state = nd_generic_event_state_of(&storage);
    nd_generic_event_view_t state_view = {
        .duration = ctrl_block->PowerAbnormalS_duration, .active = (uint8_t)(get_activeflag(instance, RecordId) ? 1 : 0),
        .accumulated_seconds = ctrl_block->PowerAbnormalS_acc_time,
    };
    nd_generic_event_set(state, &state_view);

    //上电运行只结束
    nd_event_transition_t result = nd_generic_event_step(state, 1, 0);
    nd_generic_event_get(state, &state_view);

    ctrl_block->PowerAbnormalS_duration = state_view.duration;
    ctrl_block->PowerAbnormalS_acc_time = state_view.accumulated_seconds;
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
void PowerAbnormal_LowPower_pro(void *instance, void *task, void *mesg)
{
    struct mbase_control_block_t* ctrl_block = ((stategrid_context_t *)instance)->mbase;
    uint16_t RecordId = PowerAbnormalS;
    uint32_t* accumulate_time   = &ctrl_block->PowerAbnormalS_time_low_power_cnt;//&ctrl_block->PowerAbnormalS_acc_time;



    if (true == get_activeflag(instance, RecordId))
    {
        (*accumulate_time)++;//  累计时间累加
    }
    else
    {
        if(( ctrl_block->power_abnormal_tick == 5 ))
        {
            if (ctrl_block->PowerAbnormalS_status == ND_WIRE_STATUS_SET)
            {
                nd_event_duration_storage_t debounce_storage;
                nd_event_duration_t *debounce =
                    nd_event_duration_of(&debounce_storage);
                nd_event_duration_view_t debounce_view = {0};
                nd_event_duration_set(debounce, &debounce_view);

                if (nd_event_duration_start(debounce) == ND_EVENT_STARTED)
                {
                    set_activeflag(instance, RecordId); //停电下同时刷新e2p

                    ctrl_block->pd_active_flag_update = 0x5A;   //停电下 保存标志

                    recv_record_process(instance, RecordId, NULL);
                    (*accumulate_time)++;//  累计时间累加
                }
            }
        }
    }


}

