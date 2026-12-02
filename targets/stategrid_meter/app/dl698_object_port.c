#include "targets/stategrid_meter/app/dl698_object_port.h"

#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/app/metering/metering_applications.h"
#include "targets/stategrid_meter/app/stategrid_context.h"
#include "targets/stategrid_meter/mapper_698/mapper_698.h"
#include "targets/stategrid_meter/mapper_698/resource_map.h"

/* The checks resource_map_698 ran before its per-class switch. Every port
 * method repeats them so a class keeps the old order: meter type first, then
 * the ACTION time tag, then the parameter check for SET and ACTION. */
static int object_begin(void *ctx, const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;

    if (!req->no_context && check_metertype_OI_valid(instance, req->oid) < 0) {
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
    return r;
}

/* SET/ACTION success registers the programming record here, inside the target
 * method, so the protocol never calls record_storage (legacy judge rules). */
static void programming_record_side_effect(void *ctx,
                                           const nd_dl698_object_req_t *req)
{
    uint16_t oi = req->oid;
    uint8_t attribute = (uint8_t)((req->oad >> 8) & 0xFFu);
    uint8_t tag = TYPE_OAD;
    uint8_t record = 0;
    uint8_t client;

    if (req->access == ND_DL698_ACCESS_ACTION) {
        tag = TYPE_OMD;
        if ((((oi & 0xF000u) == 0x3000u)
             && ((attribute == 4u) || (attribute == 5u)))
            || (((oi & 0xF000u) == 0x5000u)
                && ((attribute == 4u) || (attribute == 5u)
                    || (attribute == 7u) || (attribute == 8u)))
            || ((oi == 0xF100u)
                && ((attribute == 4u) || (attribute == 7u)
                    || (attribute == 9u)))
            || ((oi == 0xF101u)
                && ((attribute == 1u) || (attribute == 127u)
                    || (attribute == 128u) || (attribute == 129u)))
            || (((oi == 0xF201u) || (oi == 0xF202u) || (oi == 0xF209u)
                 || (oi == 0xF205u))
                && ((attribute == 127u) || (attribute == 128u)))) {
            if ((oi == 0xF100u) && (attribute == 4u)) {
                tag = TYPE_OAD;
            }
            record = 1;
        }
    } else if (req->access == ND_DL698_ACCESS_SET) {
        record = 1;
    }

    if (!record) {
        return;
    }
    client = CA_TYPE_TER(req->ca) ? 1u : 0u;
    if (stategrid_698_connect_status(ctx, client)) {
        (void)MeterWr_obj_list_add(ctx, NULL, NULL, req->oad, tag);
    }
}

/* SET and ACTION handlers report success with a non-negative value and write
 * no encoded bytes unless they set rsp->length themselves. */
static int object_finish_set(void *ctx, const nd_dl698_object_req_t *req,
                             nd_dl698_object_rsp_t *rsp, int r)
{
    if (r < 0) {
        rsp->length = 0;
        rsp->dar = (int16_t)-r;
        return -1;
    }
    programming_record_side_effect(ctx, req);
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
        return object_finish_set(ctx, req, rsp, r);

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
        return object_finish_set(ctx, req, rsp, r);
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
        return object_finish_set(ctx, req, rsp, r);

    default:
        r = ACTION_3_Event(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(ctx, req, rsp, r);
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
        return object_finish_set(ctx, req, rsp, r);

    default:
        r = ACTION_5_Frozen(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(ctx, req, rsp, r);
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
        return object_finish_set(ctx, req, rsp, r);

    default:
        r = ACTION_8_Parameter(instance, req->oad, (uint8_t *)req->data, rsp);
        return object_finish_set(ctx, req, rsp, r);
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
        return object_finish_set(ctx, req, rsp, r);

    default:
        switch (req->oid >> 12) {
        case 0xF:
            r = ACTION_F_Other(instance, req->oad, rsp);
            break;
        default:
            rsp->dar = DAR_RW_REJECT;
            return -1;
        }
        return object_finish_set(ctx, req, rsp, r);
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

static const nd_dl698_object_port_t dl698_object_table = {
    .energy = energy,
    .demand = demand,
    .event = event,
    .freeze = freeze,
    .parameter = parameter,
    .control = control,
    .monitor = monitor,
    .other = other,
};

const nd_dl698_object_port_t *dl698_object_port(void)
{
    return &dl698_object_table;
}

static nd_dl698_object_fn port_method(uint8_t access, uint8_t oia1)
{
    const nd_dl698_object_port_t *port = &dl698_object_table;

    switch (oia1) {
    case 0x0:
        return (access == ND_DL698_ACCESS_GET) ? port->energy : NULL;
    case 0x1:
        return (access == ND_DL698_ACCESS_GET) ? port->demand : NULL;
    case 0x2:
    case 0x4:
        return port->parameter;
    case 0x3:
        return port->event;
    case 0x5:
        return port->freeze;
    case 0x6:
    case 0xE:
        return port->monitor;
    case 0x7:
    case 0xF:
        return port->other;
    case 0x8:
        return port->control;
    default:
        return NULL;
    }
}

/* The product's resource-map entry: reads and writes decoded 698 values for
 * the display, event and 645 mappers. `ctx` is NULL on every current call. */
int resource_map_698(void *instance, uint32_t id, uint8_t *buf,
                     uint16_t buf_size, void *ctx, uint16_t mode)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    nd_dl698_object_fn method;
    uint8_t access = ND_DL698_ACCESS_GET;
    int r;

    (void)ctx;
    if (mode == RESOURCE_MAP_SET) {
        access = ND_DL698_ACCESS_SET;
    } else if (mode == RESOURCE_MAP_ACTION) {
        access = ND_DL698_ACCESS_ACTION;
    }
    memset(&req, 0, sizeof(req));
    req.oad = id;
    req.oid = ND698_OAD_OI(id);
    req.access = access;
    req.ca = 0xFF;
    req.no_context = 1;
    req.data = buf;
    req.data_len = buf_size;
    memset(&rsp, 0, sizeof(rsp));
    rsp.req = &req;
    rsp.data = buf;
    rsp.capacity = buf_size;
    rsp.dar = DAR_SUCCESS;
    method = port_method(access, ND698_OAD_OIA1(id));
    if (method == NULL) {
        return (access == ND_DL698_ACCESS_GET) ? -DAR_OBJECT_NOT_EXIST
                                               : -DAR_RW_REJECT;
    }
    r = method(instance, &req, &rsp);
    if (r < 0) {
        return -(rsp.dar > 0 ? rsp.dar : DAR_OTHERS_ERROR);
    }
    return rsp.length;
}
