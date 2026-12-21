#ifndef ND_IDIS_DLMS_H
#define ND_IDIS_DLMS_H

#include <stddef.h>
#include <stdint.h>

#include "components/protocol/dlms/include/nd_axdr.h"
#include "components/protocol/dlms/include/nd_dlms_assoc.h"
#include "components/protocol/dlms/include/nd_dlms_server.h"

/* End-to-end DLMS endpoint for the IDIS Pack3 profile.
 *
 * A-XDR and the APDU codec frame the association; the association state and
 * the security frame-counter window gate the request; nd_dlms_server forwards
 * to the COSEM port implemented by the profile. There is no transport here:
 * the caller owns framing and passes whole AARQ/AARE PDUs. */

typedef struct {
    nd_dlms_assoc_t assoc;
    nd_dlms_security_ctx_t security;
    nd_dlms_server_t server;
    const nd_crypto_port_t *crypto;
    uint8_t associated;
} nd_idis_dlms_t;

void nd_idis_dlms_init(nd_idis_dlms_t *dlms, void *cosem_port);

/* Decode an AARQ PDU, then enter the association state machine. The wire
 * codec carries no client SAP, so the transport supplies the session SAP. */
int nd_idis_dlms_aarq(nd_idis_dlms_t *dlms, const uint8_t *pdu, size_t length,
                      uint8_t client_sap);
int nd_idis_dlms_hls_verify(nd_idis_dlms_t *dlms, int verified);
int nd_idis_dlms_release(nd_idis_dlms_t *dlms);

/* Gate a request with the association and the security replay window, then
 * dispatch through nd_dlms_server to the COSEM classes. */
int nd_idis_dlms_get(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                     uint8_t client_sap, uint16_t class_id,
                     const nd_obis_t *ln, uint8_t attribute_id,
                     const nd_axdr_reader_t *selector, nd_axdr_writer_t *out);
int nd_idis_dlms_set(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                     uint8_t client_sap, uint16_t class_id,
                     const nd_obis_t *ln, uint8_t attribute_id,
                     nd_axdr_reader_t *in);
int nd_idis_dlms_action(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                        uint8_t client_sap, uint16_t class_id,
                        const nd_obis_t *ln, uint8_t method_id,
                        nd_axdr_reader_t *in, nd_axdr_writer_t *out);

/* Bind the injected crypto/ESAM port and protect a request APDU with the
 * AES-GCM envelope. unprotect authenticates before accepting the frame
 * counter, so tampered or replayed frames return ND_ERR_ACCESS_DENIED. */
int nd_idis_dlms_bind_crypto(nd_idis_dlms_t *dlms,
                             const nd_crypto_port_t *crypto);
int nd_idis_dlms_protect(nd_idis_dlms_t *dlms, uint32_t frame_counter,
                         const uint8_t *plain, size_t plain_len,
                         uint8_t *out, size_t capacity, size_t *out_len);
int nd_idis_dlms_unprotect(nd_idis_dlms_t *dlms,
                           const uint8_t *frame, size_t frame_len,
                           uint8_t *plain, size_t capacity, size_t *plain_len);

/* Boot proof: AARQ encode/decode, association, HLS, frame-counter replay
 * rejection and one GET through the server to the clock logical-name
 * attribute. Returns 0 only when every stage matched. */
int nd_idis_dlms_self_check(nd_idis_dlms_t *dlms, uint8_t client_sap);

#endif
