#include "targets/stategrid_meter/dl698_parameter_adapter.h"

#include "nidavellir.h"
#include "port.h"

#include "application/adapters/dl698/parameter_port.h"

static int read_parameter(void *ctx, dl698_parameter_t parameter,
                          uint8_t *buffer, size_t length)
{
    struct instance_t *instance = ctx;
    uint16_t id;
    uint32_t index;

    switch (parameter) {
    case DL698_PARAM_SECURITY_MODE_EXDATA:
        id = SecurityMode_EXData;
        break;
    case DL698_PARAM_SECURITY_MODE_EN:
        id = SecurityMode_En;
        break;
    default:
        return -1;
    }

    index = ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter << 16) + id;
    return nd_get_index(instance, index, buffer, (uint16_t)length) < 0 ? -1 : 0;
}

void dl698_parameter_bind(struct instance_t *instance)
{
    static nd_dl698_parameter_port_t port;

    port.ctx = instance;
    port.read = read_parameter;
    dl698_bind_parameters(&port);
}
