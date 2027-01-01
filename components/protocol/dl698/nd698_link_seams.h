#ifndef ND698_LINK_SEAMS_H
#define ND698_LINK_SEAMS_H

#include <stdint.h>
#include "components/protocol/dl698/nd_dl698_connect_security_port.h"
#include "components/protocol/dl698/nd_dl698_esam_port.h"
#include "components/protocol/dl698/nd_dl698_record_port.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/protocol/dl698/nd_dl698_security_port.h"

int nd698_link_object_call(void *ctx, const nd_dl698_object_req_t *req, nd_dl698_object_rsp_t *rsp);
int nd698_link_security_request_check(void *ctx, const nd_dl698_security_req_t *req);
int nd698_link_security_mode_check(void *ctx, const nd_dl698_security_access_t *access);
int nd698_link_esam_verify(void *ctx, const nd_dl698_esam_verify_req_t *req, nd_dl698_esam_verify_rsp_t *rsp);
int nd698_link_esam_encode(void *ctx, const nd_dl698_esam_encode_req_t *req, nd_dl698_esam_encode_rsp_t *rsp);
int nd698_link_esam_report_sign(void *ctx, const nd_dl698_esam_sign_req_t *req, nd_dl698_esam_sign_rsp_t *rsp);
nd_dl698_connect_status_t nd698_link_connect_password_check(void *ctx, const nd_dl698_connect_password_t *req);
nd_dl698_connect_status_t nd698_link_connect_symmetry_consult(void *ctx, const nd_dl698_connect_symmetry_t *req);
nd_dl698_connect_status_t nd698_link_connect_esam_session_info(void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds);
int nd698_link_record_read(void *ctx, const nd_dl698_record_req_t *req, nd_dl698_record_rsp_t *rsp);
int nd698_link_record_captures(void *ctx, uint32_t oad, uint32_t *list, uint8_t capacity);
#ifdef __arm__
#include "components/protocol/dl698/nd698_esam.h"
#include "components/protocol/dl698/nd698_request.h"
#include "components/protocol/dl698/nd698_security.h"
int nd698_link_apply_effect(void *meter, uint8_t kind, uint8_t client, uint8_t channel, uint32_t value);
int nd698_arm_security_request_check(const nd698_request_t *request,
                                     const nd698_security_wire_t *wire);
int nd698_arm_esam_verify(const nd698_esam_fields_t *fields,
                          nd_mut_span_t *data, uint8_t *rn_store,
                          uint16_t *out_lens);
int nd698_arm_esam_encode(nd_mut_span_t *apdu,
                          const nd698_esam_fields_t *fields,
                          const nd_span_t *rn, uint16_t *data_len);
#endif

#endif
