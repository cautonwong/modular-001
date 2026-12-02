#ifndef ND_DL698_REPORT_H
#define ND_DL698_REPORT_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_request.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"

/* Report wire duties: 3011 start/end and normal report layout, the 3320 list
 * byte codec, follow-report composition and the REPORT-Response ACK walk.
 * Scheduling, retry counters, the PIID and the list/2015 state belong to the
 * product; this module only lays out bytes and drives the bound ports. Every
 * write is capacity checked; on overflow a builder
 * returns the legacy result 0 and writes nothing further. */

/* 3011 APDU body (0x88 ... end tag), without the RN/MAC tail. The 3-byte
 * 0x10 00 len prefix is present when event_type is nonzero. The record
 * package comes from the bound record port with selector 9, last_no 1 and the
 * legacy 300-byte capacity. Returns the body length or 0. */
int nd698_report_3011_body(const nd698_engine_bind_t *bind, uint8_t event_type,
                           uint8_t piid,
                           const nd_dl698_report_source_t *src,
                           nd_mut_span_t apdu);

/* Normal (3320/2015) APDU body with the 0x10 00 len prefix, without the
 * RN/MAC tail. Returns the body length or 0 when neither part is included. */
int nd698_report_normal_body(const nd698_engine_bind_t *bind, uint8_t piid,
                             const nd_dl698_report_source_t *src,
                             nd_mut_span_t apdu);

/* Legacy report tail 02 0c <random12> 04 <mac4>. `abnormal` (ESAM chip
 * abnormal) writes ff ff ff ff and allows a NULL mac; a healthy report needs
 * the 4-byte ESAM report signature over the APDU body (prefix excluded). */
int nd698_report_append_tail(nd_mut_span_t apdu, uint16_t *length,
                             uint8_t abnormal, const uint8_t random[12],
                             const uint8_t *mac);

/* 3320 list wire codec. Parse accepts count <= 60 and length >= 1+4*count;
 * encode writes the OADs little-endian and returns the bytes used, or 0. */
int nd698_report_list_parse(nd_dl698_report_list_t *list, nd_span_t wire);
uint16_t nd698_report_list_encode(const nd_dl698_report_list_t *list,
                                  nd_mut_span_t wire);

/* Follow-report marker appended before the time tag: 01 01 num, then the
 * latest OAD and/or the 2015 mask. Returns the bytes written, 0 when the port
 * says nothing follows (or the span is too small), matching the legacy
 * optional block. */
int nd698_report_follow(const nd698_engine_bind_t *bind, uint8_t channel,
                        nd_mut_span_t out);

/* ESAM report signature over the 3011/normal APDU body (3-byte prefix
 * excluded). Returns 0 and fills mac[4] on success. */
typedef int (*nd698_report_sign_fn)(void *ctx, nd_span_t apdu, uint8_t mac[4]);

/* One report job pass. Writes the report APDU to out and returns its length,
 * 0 when no report is due (or the source declined), <0 on port error. `sign`
 * is called for a healthy 3011-end or normal report; it is not called on the
 * abnormal-chip random path. The engine frames the returned APDU. */
int nd698_report_poll(const nd698_engine_bind_t *bind, uint32_t now_seconds,
                      nd698_report_sign_fn sign, void *sign_ctx,
                      nd_mut_span_t out);

/* REPORT-Response (service 8) ACK. The request parser fills request->oads
 * with the ACK body: the count octet followed by the 4-byte OADs. Wildcard
 * address and non-PLC ACKs are ignored like the legacy adapter. Drives the
 * 3320 active confirmation and the 3011 confirmation through the report port,
 * then runs the event output state. A REPORT-Response is never answered:
 * success or an ignored frame returns SILENT. */
nd698_result_t nd698_report_response(const nd698_engine_bind_t *bind,
                                     const nd698_request_t *request);

#endif
