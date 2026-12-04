#include "components/profiles/stategrid_single/include/resource_ids.h"

#include "port.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"

#include "components/protocol/dl698/parameter_port.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

static int parameter_index(dl698_parameter_t parameter, uint16_t *id)
{
    switch (parameter) {
    case DL698_PARAM_SECURITY_MODE_EXDATA:
        *id = SecurityMode_EXData;
        break;
    case DL698_PARAM_SECURITY_MODE_EN:
        *id = SecurityMode_En;
        break;
    case DL698_PARAM_REPORT_FOLLOW_EN:
        *id = FollowReport_en;
        break;
    case DL698_PARAM_REPORT_CHANNEL:
        *id = Report_channel;
        break;
    case DL698_PARAM_REPORT_ACTIVE_EN:
        *id = ActiveReport_en;
        break;
    case DL698_PARAM_REPORT_3320_LIST_IR:
        *id = Report3320_OADList1;
        break;
    case DL698_PARAM_REPORT_3320_LIST_RS485_1:
        *id = Report3320_OADList2;
        break;
    case DL698_PARAM_REPORT_3320_LIST_PLC:
        *id = Report3320_OADList3;
        break;
    case DL698_PARAM_REPORT_3320_LIST_RS485_2:
        *id = Report3320_OADList4;
        break;
    case DL698_PARAM_CONNECT_PASSWORD:
        *id = Meter_Password;
        break;
    default:
        return -1;
    }
    return 0;
}

static uint32_t parameter_address(uint16_t id)
{
    return ((uint32_t)RES_DEV_EEPROM << 24)
           + ((uint32_t)mbase_block_parameter << 16) + id;
}

int dl698_parameter_read(void *ctx, dl698_parameter_t parameter,
                         uint8_t *buffer, size_t length)
{
    uint16_t id;

    if ((ctx == NULL) || (parameter_index(parameter, &id) != 0)) {
        return -1;
    }
    return nd_get_index_port(ctx, parameter_address(id), buffer,
                             (uint16_t)length) < 0
           ? -1 : 0;
}

int dl698_parameter_write(void *ctx, dl698_parameter_t parameter,
                          const uint8_t *buffer, size_t length)
{
    uint16_t id;

    if ((ctx == NULL) || (parameter_index(parameter, &id) != 0)) {
        return -1;
    }
    return nd_set_index_port(ctx, parameter_address(id), (uint8_t *)buffer,
                             (uint16_t)length) < 0 ? -1 : 0;
}
