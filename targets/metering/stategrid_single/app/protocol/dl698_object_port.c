#include "targets/metering/stategrid_single/app/protocol/dl698_object_port.h"

#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"

/* The retired resource-map entry ran these checks before its per-class switch.
 * Every port method repeats them so a class keeps the old order: meter type
 * first, then the ACTION time tag, then the parameter check for SET/ACTION. */
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "port.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/protocol/dl698/parameter_port.h"
static int object_begin(void *ctx, const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    stategrid_context_t *instance = ctx;

    if (!req->no_context
        && nd_obj_oi_meter_type_valid(instance, req->oid) < 0) {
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

/* One entry point for all eight class groups. GET is the generated SoA table
 * plus the typed family handler; SET/ACTION are class-level multi-step state
 * machines behind the generated custom-handler table. */
static int schema_method(void *ctx, const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    int r;

    if (object_begin(ctx, req, rsp) != 0) {
        return -1;
    }
    r = nd_sg698_dispatch(ctx, req, rsp);
    if (r < 0) {
        rsp->length = 0;
        rsp->dar = (int16_t)-r;
        return -1;
    }
    rsp->length = (uint16_t)r;
    if (req->access == ND_DL698_ACCESS_GET) {
        return r;
    }
    programming_record_side_effect(ctx, req);
    return 0;
}

static const nd_dl698_object_port_t dl698_object_table = {
    .energy = schema_method,
    .demand = schema_method,
    .event = schema_method,
    .freeze = schema_method,
    .parameter = schema_method,
    .control = schema_method,
    .monitor = schema_method,
    .other = schema_method,
};

const nd_dl698_object_port_t *dl698_object_port(void)
{
    return &dl698_object_table;
}

int nd698_link_object_call(void *ctx, const nd_dl698_object_req_t *req,
                           nd_dl698_object_rsp_t *rsp)
{
    return schema_method(ctx, req, rsp);
}

/* The product's resource-map entry: reads and writes decoded 698 values for
 * the display, event and 645 adapters. `ctx` is NULL on every current call.
 * This replaces the retired generic map lookup. */
int nd_sg698_resource(void *instance, uint32_t id, uint8_t *buf,
                      uint16_t buf_size, void *ctx, uint16_t mode)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    uint8_t access = ND_DL698_ACCESS_GET;
    int r;

    (void)ctx;
    if (mode == ND_SG698_RESOURCE_SET) {
        access = ND_DL698_ACCESS_SET;
    } else if (mode == ND_SG698_RESOURCE_ACTION) {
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
    rsp.req = &req;
    rsp.data = buf;
    rsp.length = 0;
    rsp.no_reply = 0;
    /* nd_size() asks for the encoded length with buf_size 0; the retired
     * the retired resource map ignored the size argument, so a probe keeps working. */
    rsp.capacity = (uint16_t)(buf_size != 0 ? buf_size : 0xFFFFu);
    rsp.dar = DAR_SUCCESS;
    r = nd_sg698_dispatch(instance, &req, &rsp);
    return r;
}

static int parameter_index(dl698_parameter_t parameter, uint16_t *id)
{
    static const uint16_t ids[DL698_PARAM_COUNT] = {
        SecurityMode_EXData, SecurityMode_En, FollowReport_en,
        Report_channel, ActiveReport_en, Report3320_OADList1,
        Report3320_OADList2, Report3320_OADList3,
        Report3320_OADList4, Meter_Password,
    };

    if ((unsigned int)parameter >= (unsigned int)DL698_PARAM_COUNT) {
        return -1;
    }
    *id = ids[parameter];
    return 0;
}

int dl698_parameter_read(void *ctx, dl698_parameter_t parameter,
                         uint8_t *buffer, size_t length)
{
    uint16_t id;

    if ((ctx == NULL) || (parameter_index(parameter, &id) != 0)) {
        return -1;
    }
    return sg_param_read(ctx, id, buffer, (uint16_t)length) < 0
           ? -1 : 0;
}

#ifdef __arm__
#undef nd_sg698_read_oad
int nd_sg698_read_oad_arm(uint32_t oad, uint8_t *buf, uint16_t capacity)
{
    return nd_sg698_read_oad(stategrid_arm_ctx(), oad, buf, capacity);
}
#endif
