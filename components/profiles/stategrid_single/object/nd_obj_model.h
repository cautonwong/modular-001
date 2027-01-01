#ifndef ND_OBJ_MODEL_H
#define ND_OBJ_MODEL_H

#include <stdint.h>

#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/profiles/stategrid_single/object/generated/nd_obj_catalog_ids.h"

/* The object model is data plus generated switches plus one generic
 * function per legacy class handler. The generated switch matches
 * OI/attribute/index and passes the catalog row that describes the data
 * source and wire format; the generic function owns the encoding and the
 * domain access. attr/index are the OAD fields the switch matched; kind
 * selects the source family; src_a/b/c are interpreted per kind; format
 * indexes the generated nd_obj_formats table; dar is the row's default
 * failure DAR (success paths do not use it). */
typedef struct nd_obj_row {
    uint16_t src_a;
    uint16_t src_b;
    uint16_t src_c;
    uint8_t attr;
    uint8_t index;
    uint8_t kind;
    uint8_t format;
    uint8_t access;
    uint8_t dar;
} nd_obj_row_t;

/* One formats.csv row: the A-XDR shape a generic encoder consumes. */
typedef struct nd_obj_format {
    uint8_t type_tag;
    uint8_t shape;
    uint16_t length;
    uint16_t array_len;
} nd_obj_format_t;

int nd_obj_get_energy(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp);
int nd_obj_get_demand(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp);
int nd_obj_get_variable(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp);
int nd_obj_get_event(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp);
int nd_obj_get_parameter(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp);
int nd_obj_get_frozen(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp);
int nd_obj_get_collection(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp);
int nd_obj_get_aggregate(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp);
int nd_obj_get_control(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp);
int nd_obj_get_monitor(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp);
int nd_obj_get_other(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp);

int nd_obj_set_variable(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp);
int nd_obj_set_event(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp);
int nd_obj_set_parameter(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp);
int nd_obj_set_frozen(void *ctx, const nd_obj_row_t *row,
                      const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp);
int nd_obj_set_control(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp);
int nd_obj_set_other(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp);

int nd_obj_action_variable(void *ctx, const nd_obj_row_t *row,
                           const nd_dl698_object_req_t *req,
                           nd_dl698_object_rsp_t *rsp);
int nd_obj_action_event(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp);
int nd_obj_action_parameter(void *ctx, const nd_obj_row_t *row,
                            const nd_dl698_object_req_t *req,
                            nd_dl698_object_rsp_t *rsp);
int nd_obj_action_frozen(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp);
int nd_obj_action_control(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp);
int nd_obj_action_other(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp);

/* Generated SoA dispatcher (object/generated/nd_obj_dispatch.c). */
/* Table-driven parameter GET rows (general_get4_talble and the before-set
 * snapshots); encoded by the legacy table, not by a family formatter. */
int nd_obj_get_parameter_general(void *ctx, const nd_obj_row_t *row,
                                 const nd_dl698_object_req_t *req,
                                 nd_dl698_object_rsp_t *rsp);

int nd_obj_event_para_pack(void *ctx, uint32_t oad,
                           struct event_para_pack_t *pack);

int nd_sg698_dispatch(void *ctx, const nd_dl698_object_req_t *req,
                      nd_dl698_object_rsp_t *rsp);
int nd_sg698_read_oad(void *ctx, uint32_t oad, uint8_t *buf,
                      uint16_t capacity);
#ifdef __arm__
int nd_sg698_read_oad_arm(uint32_t oad, uint8_t *buf, uint16_t capacity);
#ifndef ND_OBJ_DISPATCH_IMPL
#define nd_sg698_read_oad(ctx, oad, buf, cap) ((void)(ctx), nd_sg698_read_oad_arm((oad), (buf), (cap)))
#endif
#endif
int nd_sg698_oad_supported(void *ctx, uint32_t oad);

#endif /* ND_OBJ_MODEL_H */
