#ifndef ND_APPLICATION_ADAPTERS_DL645_OBJECT_PORT_H
#define ND_APPLICATION_ADAPTERS_DL645_OBJECT_PORT_H

#include <stdint.h>

/* The 645 adapter asks the product composition root for every command-class
 * action it serves. The adapter translates the wire control code to one of
 * these semantic actions; the root switches on the action and rejects what it
 * does not implement. Raw control bytes never cross this header. The concrete
 * transport (UART, PLC, IR) stays in the target and is not part of the port. */

typedef enum {
    /* read_di */
    ND_DL645_READ_DI = 1,           /* 0x11 DI read */
    ND_DL645_READ_CALIBRATION,      /* 0x60 calibration read */
    /* write_di */
    ND_DL645_WRITE_DI,              /* 0x14 DI write */
    ND_DL645_WRITE_CALIBRATION,     /* 0x61 calibration write */
    /* control */
    ND_DL645_CONTROL_REMOTE,        /* 0x1C remote control */
    ND_DL645_CONTROL_MULTIPORT,     /* 0x1D multi-purpose port */
    /* freeze */
    ND_DL645_FREEZE_RECORD,         /* 0x16 freeze */
    /* clear */
    ND_DL645_CLEAR_METER,           /* 0x1A meter clear */
    ND_DL645_CLEAR_EVENTS,          /* 0x1B event clear */
    /* upgrade */
    ND_DL645_UPGRADE_IMAGE_READ,    /* 0x01 image read */
    ND_DL645_UPGRADE_IMAGE_WRITE,   /* 0x04 image transfer */
    ND_DL645_UPGRADE_FILE,          /* 0xFA upgrade file */
    /* security */
    ND_DL645_SECURITY_AUTHENTICATE, /* 0x03 authentication */
    /* other */
    ND_DL645_OTHER_TIME_ADJUST,     /* 0x08 broadcast time adjust */
    ND_DL645_OTHER_WRITE_ADDRESS,   /* 0x15 address write */
    ND_DL645_OTHER_SET_BAUD,        /* 0x17 baud rate change */
    ND_DL645_OTHER_VENDOR           /* 0x1F vendor extension */
} nd_dl645_action_t;

typedef struct nd_dl645_request {
    nd_dl645_action_t action; /* semantic action; never a wire control byte */
    uint8_t channel;          /* link the frame arrived on */
    uint8_t *rx;              /* decoded request bytes at the method offset */
    uint16_t rx_len;          /* whole received APDU length */
    uint8_t *tx;              /* adapter-owned response buffer */
    uint8_t *tx_len;          /* response length; legacy 8-bit contract */
} nd_dl645_request_t;

struct context_645_t;

typedef int8_t (*nd_dl645_action_fn)(void *ctx, struct context_645_t *link,
                                     const nd_dl645_request_t *req);

/* The table holds no state so the product publishes one static const copy;
 * the opaque context is bound by the composition root in the consumer's
 * context and passed with every call. */
/* Cardinality >= 2 protocol seam: targets/metering/stategrid_single/app/dl645_object_port.c
 * and the host fakes in tests/unit/test_nd645_engine.c and test_nd645_report.c.
 * -fstack-usage: callees are those implementations only. */
typedef struct nd_dl645_object_port {
    nd_dl645_action_fn read_di;
    nd_dl645_action_fn write_di;
    nd_dl645_action_fn control;
    nd_dl645_action_fn freeze;
    nd_dl645_action_fn clear;
    nd_dl645_action_fn upgrade;
    nd_dl645_action_fn security;
    nd_dl645_action_fn other;
} nd_dl645_object_port_t;

#endif /* ND_APPLICATION_ADAPTERS_DL645_OBJECT_PORT_H */
