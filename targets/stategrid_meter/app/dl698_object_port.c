#include "targets/stategrid_meter/app/dl698_object_port.h"

#include "application/adapters/dl698/fr_698.h"
#include "targets/stategrid_meter/app/metering/metering_applications.h"
#include "targets/stategrid_meter/mapper_698/mapper_698.h"
#include "targets/stategrid_meter/mapper_698/resource_map.h"

/* The checks resource_map_698 ran before its per-class switch. Every port
 * method repeats them so a class keeps the old order: meter type first, then
 * the ACTION time tag, then the parameter check for SET and ACTION. */
static int object_begin(void *ctx, const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;

    if (check_metertype_OI_valid(instance, req->oid) < 0) {
        rsp->dar = DAR_OBJECT_UNDEF;
        return -1;
    }

    if (req->access != ND_DL698_ACCESS_GET) {
        if ((req->access == ND_DL698_ACCESS_ACTION)
            && (1 != req->time_tag_valid) && (req->time_tag[0] == 1)) {
            rsp->dar = DAR_TIME_TAG_INVALID;
            return -1;
        }
        (void)Check_para_Pro(instance);
    }
    return 0;
}

static int object_finish(nd_dl698_object_rsp_t *rsp, int r)
{
    if (r < 0) {
        rsp->length = 0;
        rsp->dar = (int16_t)-r;
        return -1;
    }
    rsp->length = (uint16_t)r;
    return 0;
}

static int energy(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }
    if (req->access != ND_DL698_ACCESS_GET) {
        rsp->dar = DAR_RW_REJECT;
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
    return object_finish(rsp, r);
}

static int demand(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }
    if (req->access != ND_DL698_ACCESS_GET) {
        rsp->dar = DAR_RW_REJECT;
        return -1;
    }

    switch (req->oid) {
    case 0x1100:
        r = GET_1_Demand(instance, req->oad, rsp->data, (void *)req);
        break;
    default:
        rsp->dar = DAR_OBJECT_NOT_EXIST;
        return -1;
    }
    return object_finish(rsp, r);
}

/* The remaining classes keep refusing until their call sites land. */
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
    instance->dl698_object.demand = demand;
    instance->dl698_object.event = reject;
    instance->dl698_object.freeze = reject;
    instance->dl698_object.parameter = reject;
    instance->dl698_object.control = reject;
    instance->dl698_object.monitor = reject;
    instance->dl698_object.other = reject;
}
