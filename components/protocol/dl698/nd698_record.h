#ifndef ND_DL698_RECORD_H
#define ND_DL698_RECORD_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_request.h"
#include "components/protocol/dl698/nd698_types.h"

/* GET-Request-Record/RecordList (choice 3/4) selection and framing.
 *
 * `req->oads` spans the service body after the PIID exactly as carried:
 *   choice 3  OAD + RSD + RCSD
 *   choice 4  count form + count * (OAD + RSD + RCSD)
 * The RSD/RCSD typed values carry no tag byte; the selectors and capture
 * OADs are decoded by nd698_axdr. The engine owns the service/choice/PIID
 * prefix and the count byte for choice 4; the handler appends OAD, the RCSD
 * echo, the success flag and the record package.
 *
 * RCSD count 0 (any record OAD except 0x50020200) is left at count 0: the
 * decoder reports rcsd_n == 0 and the product record port expands the
 * default capture list inside its own read (rule
 * record_default_capture_list). The response echoes a zero RCSD count while
 * the record package bytes match the expanded selection. 0x50020200 returns
 * DAR_RW_REJECT (rule record_special_oad_reject).
 *
 * Product access is only through bind->record_port; the handler never reads
 * meter_base, record_storage or target code. A port failure encodes its
 * positive DAR and stops the list. The 3320-list confirmation and index save
 * run inside the target record read (rule report_3320_confirm_side_effect);
 * programming-record registration belongs to the target object port's
 * SET/ACTION methods (rule programming_record_side_effect). */

nd698_result_t nd698_record_get(const nd698_engine_bind_t *bind,
                                const nd698_request_t *req,
                                nd_mut_span_t out, uint16_t *out_len);

#endif
