#ifndef ND_DL698_OBJECT_H
#define ND_DL698_OBJECT_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_request.h"
#include "components/protocol/dl698/nd698_types.h"

/* GET, SET and ACTION object walking for the 698 engine.
 *
 * The engine decodes the request and owns the service/choice/PIID prefix and,
 * for list choices, the OAD count byte. These handlers append only the
 * per-item response body and never write allocation, globals or APDU offsets.
 *
 * `req->oads` spans the service body after the PIID exactly as carried, with
 * the A-XDR count form included for list choices:
 *   GET 1 (normal)        OAD
 *   GET 2 (normal-list)   count form + count * OAD
 *   GET 5 (next)          two ignored bytes
 *   SET/ACTION 1          OAD + one A-XDR value
 *   SET/ACTION 2, 3       count form + count * (OAD + value)
 *                         (choice 3 also carries getOAD + one delay byte)
 * Record choices 3/4 belong to nd698_record_get. GET choices 6 and 23 are
 * rejected by request dispatch before a handler runs; passing them here
 * returns ND698_STATUS_ERROR.
 *
 * `out` is the response body scratch after the engine prefix. `out.len` is
 * ignored on entry; `*out_len` receives the bytes appended. Per-item DARs are
 * encoded in the body exactly as the wire carries them; the result status is
 * OK whenever the legacy body was produced, including partial bodies that
 * stop a list early. ND698_STATUS_ERROR means the engine must build the
 * single error response instead.
 *
 * The engine applies the legacy empty-body fallback: when *out_len is 0 for
 * GET/SET/ACTION it replaces the answer with ERROR-S-Response and
 * DAR_OTHERS_ERROR, which is how GET choice 5 (next) and an all-skipped list
 * answer on the wire.
 *
 * `no_reply` (SET/ACTION) reports that a product method asked to suppress the
 * answer; it is only ever raised on a successful method call and latches for
 * the request. `zero_service` reports the legacy ACTION-then-GET deny quirk:
 * the old handler zeroed response byte 0 when the synthesized GET was denied
 * before any earlier then-GET had written a flag. Both out parameters may be
 * NULL. `access` selects SET or ACTION behavior and must match req->service.
 * Product requests carry bind->channel (design §3.8), not req->channel.
 *
 * Unlike the legacy walker, a SET/ACTION item steps over its A-XDR value even
 * on success. The old handler left the cursor on the value (the port call
 * return was 0), so a second list item or the then-GET OAD was read from the
 * value bytes; stepping keeps list and then-GET requests parseable. */

nd698_result_t nd698_object_get(const nd698_engine_bind_t *bind,
                                const nd698_request_t *req,
                                nd_mut_span_t out, uint16_t *out_len);

nd698_result_t nd698_object_set_action(const nd698_engine_bind_t *bind,
                                       const nd698_request_t *req,
                                       nd_mut_span_t out, uint16_t *out_len,
                                       uint8_t access, uint8_t *no_reply,
                                       uint8_t *zero_service);

#endif
