#include "targets/stategrid_meter/app/dl698_object_port.h"

#include "application/adapters/dl698/fr_698.h"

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
    instance->dl698_object.energy = reject;
    instance->dl698_object.demand = reject;
    instance->dl698_object.event = reject;
    instance->dl698_object.freeze = reject;
    instance->dl698_object.parameter = reject;
    instance->dl698_object.control = reject;
    instance->dl698_object.monitor = reject;
    instance->dl698_object.other = reject;
}
