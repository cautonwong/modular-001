#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/utils/utils.h"


const uint8_t name_rs485[5] = {'R', 'S', '4', '8', '5'};
const uint8_t name_ir[5] = {'I', 'N', 'F', 'R', 'A'};
const uint8_t name_plc[3] = {'P', 'L', 'C'};
const uint8_t name_relay[5] = {'R', 'E', 'L', 'A', 'Y'};

uint8_t get_current_plc_baud(void *instance)
{
    uint8_t baud = DEF_BAUT_PLC;
    if(nd_mbase_Baut_plc_neg(nd_mb_mbase(instance)) <= 10)
    {
        baud = nd_mbase_Baut_plc_neg(nd_mb_mbase(instance));    //载波协商波特率
    }
    else
    {
        if(nd_mbase_Baut_plc(nd_mb_mbase(instance)) <= 10)
            baud = nd_mbase_Baut_plc(nd_mb_mbase(instance));    //载波设置波特率
    }

    return baud;
}
