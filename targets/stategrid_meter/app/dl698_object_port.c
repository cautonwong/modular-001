#include "targets/stategrid_meter/app/dl698_object_port.h"

#include "application/adapters/dl698/fr_698.h"
#include "targets/stategrid_meter/mapper_698/mapper_698.h"
#include "targets/stategrid_meter/mapper_698/resource_map.h"

/* Energy is the first class on the port. The switch lists the OI values
 * GET_0_Energy accepts; the handler still owns the attribute and index
 * details. */
static int energy(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (check_metertype_OI_valid(instance, req->oid) < 0) {
        rsp->dar = DAR_OBJECT_UNDEF;
        return -1;
    }

    switch (req->oid) {
    case 0x0000:
    case 0x0010:
    case 0x0020:
        r = GET_0_Energy(instance, req->oad, rsp->data, 0, NULL);
        break;
    default:
        rsp->dar = DAR_OBJECT_NOT_EXIST;
        return -1;
    }

    if (r < 0) {
        rsp->length = 0;
        rsp->dar = (int16_t)-r;
        return -1;
    }
    rsp->length = (uint16_t)r;
    return 0;
}

/* Phase 1 placeholder: each class refuses until its call site and the
 * forwarding implementation land in the following commits. */
static int reject(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp)
{
    (void)ctx;
    (void)req;
    rsp->length = 0;
    rsp->dar = DAR_RW_REJECT;
    return -1;
}

void dl698_object_port_attach(stategrid_context_t *instance)
{
    instance->dl698_object.ctx = instance;
    instance->dl698_object.energy = energy;
    instance->dl698_object.demand = reject;
    instance->dl698_object.event = reject;
    instance->dl698_object.freeze = reject;
    instance->dl698_object.parameter = reject;
    instance->dl698_object.control = reject;
    instance->dl698_object.monitor = reject;
    instance->dl698_object.other = reject;
}
