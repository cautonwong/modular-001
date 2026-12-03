#ifndef ND_DL698_ESAM_H
#define ND_DL698_ESAM_H

#include <stdint.h>

#include "components/core/types/nd_span.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_esam_port.h"

/* Mechanism fields that follow the SECURITY header (SID, AttachData, RN,
 * MAC) plus the response tail that carries the verification bytes. The wire
 * spans point into the request APDU and never outlive the call. */

typedef struct {
    uint8_t choice;              /* enum nd_dl698_esam_choice */
    uint8_t raw_security_choice;
    uint8_t raw_verification;
    uint8_t from_terminal;
    uint8_t report_response;
    uint32_t sid;
    nd_span_t attach;
    uint16_t attach_encoded_len;
    nd_span_t rn;
    uint16_t rn_encoded_len;
    nd_span_t mac;
    uint16_t mac_encoded_len;
} nd698_esam_fields_t;

/* Parse the mechanism fields at offset for the given verification choice.
 * Returns 0 or -1 on a truncated frame. */
int nd698_esam_parse(nd_span_t apdu, uint16_t offset,
                     uint8_t raw_security_choice, uint8_t raw_verification,
                     uint8_t from_terminal, uint8_t report_response,
                     nd698_esam_fields_t *fields);

/* Verify through the port. On success the decrypted data sits in `data` and
 * response_len is the length the pipeline continues with. rn_len is the
 * stored RN length (0 unless the mechanism carried RN) and apdu_len_add is
 * the mechanism bytes the frame carries after the verification octet. */
nd698_result_t nd698_esam_verify(const nd_dl698_esam_port_t *port, void *ctx,
                                 const nd698_esam_fields_t *fields,
                                 nd_mut_span_t data, uint8_t *mac_out,
                                 uint16_t mac_capacity, uint8_t *rn_store,
                                 uint16_t rn_capacity,
                                 uint16_t *response_len, uint16_t *rn_len,
                                 uint16_t *apdu_len_add);

/* Encode the built response in place and append the verification tail.
 * data_len is the protected length before the tail. Returns the new APDU
 * length or -1. */
int nd698_esam_encode(const nd_dl698_esam_port_t *port, void *ctx,
                      nd_mut_span_t apdu,
                      const nd698_esam_fields_t *fields, nd_span_t rn,
                      uint8_t *mac_out, uint16_t mac_capacity,
                      uint16_t *data_len);

#endif
