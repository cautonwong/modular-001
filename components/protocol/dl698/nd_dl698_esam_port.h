#ifndef ND_DL698_ESAM_PORT_H
#define ND_DL698_ESAM_PORT_H

#include <stdint.h>

/* 698 ESAM chip work behind the security layer. The protocol decodes the
 * A-XDR mechanism fields and owns the final APDU assembly and DAR mapping;
 * the product runs the chip calls and writes response/MAC bytes into the
 * caller-owned buffers. The implementation switches explicitly on `choice`;
 * the *_encoded_len fields describe the wire and never select the
 * structure. */

enum nd_dl698_esam_choice {
    ND_DL698_ESAM_SID_MAC = 0,
    ND_DL698_ESAM_RN = 1,
    ND_DL698_ESAM_RN_MAC = 2,
    ND_DL698_ESAM_SID = 3
};

typedef struct nd_dl698_esam_verify_req {
    uint8_t choice;              /* enum nd_dl698_esam_choice */
    uint8_t security_choice;     /* ND_SECURITY_CHOICE_* */
    uint8_t from_terminal;       /* CA_TYPE_TER */
    uint8_t report_response;     /* SECURITY-Response carrying REPORT-Response */
    uint32_t sid;                /* SID/SID_MAC: decoded SID */
    const uint8_t *attach;       /* SID: decoded AttachData */
    uint16_t attach_len;
    uint16_t attach_encoded_len; /* A-XDR header bytes before attach */
    const uint8_t *rn;           /* RN/RN_MAC: decoded RN */
    uint16_t rn_len;
    uint16_t rn_encoded_len;
    const uint8_t *mac;          /* SID_MAC/RN_MAC: decoded MAC */
    uint16_t mac_len;
    uint16_t mac_encoded_len;
    const uint8_t *data;         /* protected security data */
    uint16_t data_len;
    uint8_t *out;                /* caller-owned response buffer */
    uint16_t capacity;
    uint8_t *mac_out;            /* caller-owned MAC buffer */
    uint16_t mac_capacity;
    uint8_t *rn_store;           /* caller-owned RN store */
    uint16_t rn_store_capacity;
} nd_dl698_esam_verify_req_t;

typedef struct nd_dl698_esam_verify_rsp {
    int result;                  /* flow result: length, 0 silent, <0 error */
    uint16_t out_len;
    uint16_t mac_len;
    uint16_t rn_len;             /* stored RN length */
    /* Total request bytes the mechanism consumed: SID (4) plus the A-XDR
     * header and payload of each decoded field (AttachData/RN/MAC). The
     * engine checks the frame APDU ends after these bytes. */
    uint16_t apdu_len_add;
} nd_dl698_esam_verify_rsp_t;

typedef struct nd_dl698_esam_encode_req {
    uint8_t security_choice;     /* ND_SECURITY_CHOICE_* */
    uint8_t verification_choice; /* ND_SECURITY_AUTH_* */
    uint8_t from_terminal;
    const uint8_t *data;         /* response bytes to protect */
    uint16_t data_len;
    const uint8_t *rn;
    uint16_t rn_len;
    uint8_t *out;                /* caller-owned output buffer */
    uint16_t capacity;
    uint8_t *mac_out;            /* caller-owned MAC buffer */
    uint16_t mac_capacity;
} nd_dl698_esam_encode_req_t;

typedef struct nd_dl698_esam_encode_rsp {
    int result;                  /* 1 encoded, <0 error */
    uint16_t out_len;
    uint16_t mac_len;            /* 0 or 4; protocol appends the tail */
} nd_dl698_esam_encode_rsp_t;

/* Report signature over a built 3011/normal APDU body. The product runs the
 * chip command and writes 4 MAC bytes; the protocol appends them in the
 * 02 0c random 04 mac tail. */
typedef struct nd_dl698_esam_sign_req {
    const uint8_t *data;
    uint16_t data_len;
    uint8_t *mac_out;
    uint16_t mac_capacity;
} nd_dl698_esam_sign_req_t;

typedef struct nd_dl698_esam_sign_rsp {
    int result;                  /* 1 signed, <0 error */
    uint16_t mac_len;            /* 4 on success */
} nd_dl698_esam_sign_rsp_t;

/* Cardinality >= 2 protocol seam: targets/metering/stategrid_single/security/dl698_esam_port.c
 * and the host fakes in tests/unit/test_nd698_esam.c, test_nd698_report.c,
 * test_nd698_security_wrap.c and test_esam_port_bounds.c. -fstack-usage: callees
 * are those implementations only. */
typedef struct nd_dl698_esam_port {
    int (*verify)(void *ctx, const nd_dl698_esam_verify_req_t *req,
                  nd_dl698_esam_verify_rsp_t *rsp);
    int (*encode)(void *ctx, const nd_dl698_esam_encode_req_t *req,
                  nd_dl698_esam_encode_rsp_t *rsp);
    int (*report_sign)(void *ctx, const nd_dl698_esam_sign_req_t *req,
                       nd_dl698_esam_sign_rsp_t *rsp);
} nd_dl698_esam_port_t;

#endif
