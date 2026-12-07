#ifndef ND_PROTOCOL_DL698_RECORD_PORT_H
#define ND_PROTOCOL_DL698_RECORD_PORT_H

#include <stdint.h>

/* The 698 adapter decodes the RSD/RCSD selection, checks the security mode and
 * owns the response framing; the product only performs the record selection it
 * decoded: turning the OAD/capture list into stored-record reads and writing
 * the record package. The request carries decoded values only; the table holds
 * no state and the composition root binds the static const table and a
 * per-link context once. */

#define ND_DL698_RECORD_MAX_RCSD 30u

/* DAR codes the record package can report through rsp.dar. */
enum {
    ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST = 6,
    ND_DL698_RECORD_DAR_BUFFER_OVERFLOW = 8,
    ND_DL698_RECORD_DAR_OTHERS_ERROR = 255,
};

typedef struct nd_dl698_record_req {
    uint32_t oad;        /* requested record OAD */
    uint8_t selector;    /* decoded RSD selector: 0, 1, 2 or 9 */
    uint8_t mode;        /* decoded search mode: 0 all, 1 sequence, 2/3 time */
    uint16_t last_no;    /* selector 9: read the last N records */
    uint32_t start_mark; /* decoded search start */
    uint32_t end_mark;   /* decoded search end */
    uint32_t interval;   /* decoded search interval in seconds */
    uint32_t interval_special; /* month interval override */
    const uint32_t *rcsd; /* rcsd_n capture OADs; no count slot */
    uint8_t rcsd_n;
    uint8_t *out;        /* package buffer; the count header reserve is inside */
    uint16_t capacity;   /* package bytes available after the caller's reserve */
} nd_dl698_record_req_t;

typedef struct nd_dl698_record_rsp {
    uint16_t length;     /* package bytes written at out */
    int16_t dar;         /* positive DAR when the record read fails */
} nd_dl698_record_rsp_t;

/* Cardinality >= 2 protocol seam: targets/metering/stategrid_single/app/dl698_record_port.c
 * and the host fakes in tests/unit/test_nd698_record.c and test_nd698_report.c.
 * -fstack-usage: callees are those implementations only. */
typedef struct nd_dl698_record_port {
    int (*read)(void *ctx, const nd_dl698_record_req_t *req,
                nd_dl698_record_rsp_t *rsp);
    /* Default capture list for an RCSD count of zero: writes up to capacity
     * OADs and returns the count, or <0 on failure. The protocol calls this
     * while decoding the request so the echo and every failure path see the
     * same expanded list. */
    int (*captures)(void *ctx, uint32_t oad, uint32_t *list,
                    uint16_t capacity);
} nd_dl698_record_port_t;

#endif /* ND_PROTOCOL_DL698_RECORD_PORT_H */
