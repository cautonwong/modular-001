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

/* SET and ACTION handlers report success with a non-negative value and write
 * no encoded bytes unless they set rsp->length themselves. */
static int object_finish_set(nd_dl698_object_rsp_t *rsp, int r)
{
    if (r < 0) {
        rsp->length = 0;
        rsp->dar = (int16_t)-r;
        return -1;
    }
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

static int parameter(void *ctx, const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }

    switch (req->access) {
    case ND_DL698_ACCESS_GET:
        switch (req->oid >> 12) {
        case 0x2:
            r = GET_2_Variable(instance, req->oad, rsp->data, 0, rsp);
            break;
        case 0x4:
            r = GET_4_Parameter(instance, req->oad, rsp->data, rsp);
            break;
        default:
            rsp->dar = DAR_OBJECT_NOT_EXIST;
            return -1;
        }
        return object_finish(rsp, r);

    case ND_DL698_ACCESS_SET:
        switch (req->oid >> 12) {
        case 0x2:
            r = SET_2_Variable(instance, req->oad, (uint8_t *)req->data, rsp);
            break;
        case 0x4:
            r = SET_4_Parameter(instance, req->oad, (uint8_t *)req->data,
                                req->data_len, rsp);
            break;
        default:
            rsp->dar = DAR_RW_REJECT;
            return -1;
        }
        return object_finish_set(rsp, r);

    default:
        switch (req->oid >> 12) {
        case 0x2:
            r = ACTION_2_Variable(instance, req->oad, (uint8_t *)req->data,
                                  rsp);
            break;
        case 0x4:
            r = ACTION_4_Parameter(instance, req->oad, (uint8_t *)req->data,
                                   rsp);
            break;
        default:
            rsp->dar = DAR_RW_REJECT;
            return -1;
        }
        return object_finish_set(rsp, r);
    }
}

static int event(void *ctx, const nd_dl698_object_req_t *req,
                 nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }

    switch (req->access) {
    case ND_DL698_ACCESS_GET:
        r = GET_3_Event(instance, req->oad, rsp->data, rsp);
        return object_finish(rsp, r);

    case ND_DL698_ACCESS_SET:
        r = SET_3_Event(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(rsp, r);

    default:
        r = ACTION_3_Event(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(rsp, r);
    }
}

static int freeze(void *ctx, const nd_dl698_object_req_t *req,
                  nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }

    switch (req->access) {
    case ND_DL698_ACCESS_GET:
        r = GET_5_Frozen(instance, req->oad, rsp->data, rsp);
        return object_finish(rsp, r);

    case ND_DL698_ACCESS_SET:
        r = SET_5_Frozen(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(rsp, r);

    default:
        r = ACTION_5_Frozen(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(rsp, r);
    }
}

static int control(void *ctx, const nd_dl698_object_req_t *req,
                   nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }

    switch (req->access) {
    case ND_DL698_ACCESS_GET:
        r = GET_8_Control(instance, req->oad, rsp->data, rsp);
        return object_finish(rsp, r);

    case ND_DL698_ACCESS_SET:
        r = SET_8_Control(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(rsp, r);

    default:
        r = ACTION_8_Parameter(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(rsp, r);
    }
}

static int other(void *ctx, const nd_dl698_object_req_t *req,
                 nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }

    switch (req->access) {
    case ND_DL698_ACCESS_GET:
        switch (req->oid >> 12) {
        case 0x7:
            r = GET_7_Aggregate(instance, req->oad, rsp->data, rsp);
            break;
        case 0xF:
            r = GET_f_Other(instance, req->oad, rsp->data, rsp);
            break;
        default:
            rsp->dar = DAR_OBJECT_NOT_EXIST;
            return -1;
        }
        return object_finish(rsp, r);

    case ND_DL698_ACCESS_SET:
        switch (req->oid >> 12) {
        case 0xF:
            r = SET_f_Other(instance, req->oad, (uint8_t *)req->data, rsp);
            break;
        default:
            rsp->dar = DAR_RW_REJECT;
            return -1;
        }
        return object_finish_set(rsp, r);

    default:
        switch (req->oid >> 12) {
        case 0xF:
            r = ACTION_F_Other(instance, req->oad, rsp);
            break;
        default:
            rsp->dar = DAR_RW_REJECT;
            return -1;
        }
        return object_finish_set(rsp, r);
    }
}

static int monitor(void *ctx, const nd_dl698_object_req_t *req,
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

    switch (req->oid >> 12) {
    case 0x6:
        r = GET_6_Collection(instance, req->oad, rsp->data, rsp);
        break;
    case 0xE:
        r = GET_e_Monitor(instance, req->oad, rsp->data, rsp);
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
    instance->dl698_object.event = event;
    instance->dl698_object.freeze = freeze;
    instance->dl698_object.parameter = parameter;
    instance->dl698_object.control = control;
    instance->dl698_object.monitor = monitor;
    instance->dl698_object.other = other;
}
