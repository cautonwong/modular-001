#include "components/protocol/dl645/nd645_request.h"

#include <string.h>

uint8_t nd645_addr_all(const uint8_t addr[ND645_ADDR_LEN], uint8_t value)
{
    uint8_t i;

    for (i = 0; i < ND645_ADDR_LEN; i++) {
        if (addr[i] != value) {
            return 1;
        }
    }
    return 0;
}

uint8_t nd645_addr_match(uint8_t addr[ND645_ADDR_LEN],
                         const uint8_t tsa[ND645_ADDR_LEN], uint8_t wildcard)
{
    uint8_t i;

    if (wildcard != 0u) {
        for (i = 0; i < ND645_ADDR_LEN; i++) {
            if (addr[ND645_ADDR_LEN - 1u - i] == 0xAAu) {
                addr[ND645_ADDR_LEN - 1u - i] = tsa[ND645_ADDR_LEN - 1u - i];
            } else {
                break;
            }
        }
    }
    for (i = 0; i < ND645_ADDR_LEN; i++) {
        if (addr[i] != tsa[i]) {
            return 1;
        }
    }
    return 0;
}

uint8_t nd645_request_classify(const uint8_t addr[ND645_ADDR_LEN],
                               const uint8_t tsa[ND645_ADDR_LEN])
{
    uint8_t copy[ND645_ADDR_LEN];

    memcpy(copy, addr, sizeof(copy));
    if (nd645_addr_match(copy, tsa, 0) == 0u) {
        return SA_TYPE_SINGLE645;
    }
    memcpy(copy, addr, sizeof(copy));
    if (nd645_addr_match(copy, tsa, 1) == 0u) {
        return SA_TYPE_GENERAL645;
    }
    if (nd645_addr_all(addr, 0x99u) == 0u) {
        return SA_TYPE_BROADECAST645;
    }
    return SA_TYPE_NONE645;
}

void nd645_request_decode(nd645_request_t *request, const uint8_t *buf,
                          uint16_t len)
{
    uint16_t i;
    uint8_t *scrambled;
    uint8_t *data;
    uint16_t data_len;

    if ((request == NULL) || (buf == NULL) || (len < ND645_OVERHEAD)) {
        return;
    }
    memset(request, 0, sizeof(*request));
    request->ctrl = buf[8];
    memcpy(request->addr, buf + 1, ND645_ADDR_LEN);
    if (request->ctrl == ND645_LONG_CTRL) {
        data = (uint8_t *)(buf + 11);
        data_len = (uint16_t)((uint16_t)buf[9] | ((uint16_t)buf[10] << 8));
    } else {
        data = (uint8_t *)(buf + 10);
        data_len = buf[9];
    }
    /* The wire length must fit the bytes actually received: the scramble
     * loop walks data_len bytes from offset 10 and the long form starts its
     * data at offset 11. Use the actual data offset so a 12-byte long frame
     * with data_len 2 cannot read buf[11]. */
    if ((uint32_t)data_len + (uint32_t)(data - buf) > len) {
        return;
    }
    /* The legacy decode unscrambles from offset 10 for every control byte,
     * so a long frame leaves its last data byte scrambled and folds the
     * length-high byte; the wire oracle depends on it. */
    scrambled = (uint8_t *)(buf + 10);
    for (i = 0; i < data_len; i++) {
        scrambled[i] = (uint8_t)(scrambled[i] - ND645_OFFSET);
    }
    request->data = data;
    request->data_len = data_len;
    request->id = 0u;
    if (data_len >= 4u) {
        request->id = (uint32_t)scrambled[0] | ((uint32_t)scrambled[1] << 8)
                      | ((uint32_t)scrambled[2] << 16)
                      | ((uint32_t)scrambled[3] << 24);
    }
    request->sa = SA_TYPE_NONE645;
}

/* Address gate a control byte applies before its route is taken. */
enum {
    ND645_MATCH_ANY = 0,
    ND645_MATCH_EXACT,
    ND645_MATCH_WILD,
    ND645_MATCH_BROADCAST,   /* all-0xAA and no data */
    ND645_MATCH_WRITE_DI     /* exact, or wildcard carrying the DI id */
};

typedef struct {
    uint8_t ctrl;
    uint8_t match;
    uint8_t dispatch;
    uint8_t action;
    uint16_t rx_offset;
    uint8_t readback;
} nd645_route_desc_t;

/* The legacy control-byte dispatch table, one row per accepted control. */
static const nd645_route_desc_t k_routes[] = {
    { 0x01, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_UPGRADE_IMAGE_READ, 10, 1 },
    { 0x04, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_UPGRADE_IMAGE_WRITE, 10, 1 },
    { 0x03, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_SECURITY_AUTHENTICATE, 10, 1 },
    { 0x08, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_OTHER_TIME_ADJUST, 0, 0 },
    { 0x11, ND645_MATCH_WILD, ND645_DISPATCH_OBJECT, ND_DL645_READ_DI, 10, 1 },
    { 0x12, ND645_MATCH_EXACT, ND645_DISPATCH_FOLLOW, 0, 0, 0 },
    { 0x13, ND645_MATCH_BROADCAST, ND645_DISPATCH_ADDRESS, 0, 0, 0 },
    { 0x14, ND645_MATCH_WRITE_DI, ND645_DISPATCH_OBJECT, ND_DL645_WRITE_DI, 10, 1 },
    { 0x15, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_OTHER_WRITE_ADDRESS, 0, 0 },
    { 0x16, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_FREEZE_RECORD, 0, 0 },
    { 0x17, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_OTHER_SET_BAUD, 0, 0 },
    { 0x1A, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_CLEAR_METER, 0, 1 },
    { 0x1B, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_CLEAR_EVENTS, 0, 1 },
    { 0x1C, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_CONTROL_REMOTE, 0, 1 },
    { 0x1D, ND645_MATCH_ANY, ND645_DISPATCH_OBJECT, ND_DL645_CONTROL_MULTIPORT, 0, 0 },
    { 0x1F, ND645_MATCH_EXACT, ND645_DISPATCH_OBJECT, ND_DL645_OTHER_VENDOR, 10, 1 },
    { ND645_LONG_CTRL, ND645_MATCH_EXACT, ND645_DISPATCH_OBJECT, ND_DL645_UPGRADE_FILE, 11, 1 },
    { 0x60, ND645_MATCH_WILD, ND645_DISPATCH_OBJECT, ND_DL645_READ_CALIBRATION, 10, 1 },
    { 0x61, ND645_MATCH_WILD, ND645_DISPATCH_OBJECT, ND_DL645_WRITE_CALIBRATION, 10, 1 },
};

static nd645_route_t route_make(nd645_dispatch_t dispatch,
                                nd_dl645_action_t action, uint16_t offset,
                                uint8_t readback)
{
    return (nd645_route_t){ dispatch, action, offset, readback };
}

static int route_match(uint8_t match, uint8_t addr[ND645_ADDR_LEN],
                       const uint8_t tsa[ND645_ADDR_LEN],
                       const nd645_request_t *request)
{
    switch (match) {
    case ND645_MATCH_ANY:
        return 1;
    case ND645_MATCH_EXACT:
        return nd645_addr_match(addr, tsa, 0) == 0u;
    case ND645_MATCH_WILD:
        return nd645_addr_match(addr, tsa, 1) == 0u;
    case ND645_MATCH_BROADCAST:
        return (nd645_addr_all(addr, 0xAAu) == 0u)
               && (request->data_len == 0u);
    default: /* ND645_MATCH_WRITE_DI */
        return (nd645_addr_match(addr, tsa, 0) == 0u)
               || ((nd645_addr_match(addr, tsa, 1) == 0u)
                   && (request->id == 0xA8000100u));
    }
}

nd645_route_t nd645_request_route(const nd645_request_t *request,
                                  uint8_t frame_addr[ND645_ADDR_LEN],
                                  const uint8_t tsa[ND645_ADDR_LEN])
{
    const nd645_route_desc_t *row = NULL;
    uint8_t i;

    for (i = 0; i < (uint8_t)(sizeof(k_routes) / sizeof(k_routes[0])); i++) {
        if (k_routes[i].ctrl == request->ctrl) {
            row = &k_routes[i];
            break;
        }
    }
    if (row == NULL) {
        /* The legacy default still reaches the object port with action 0. */
        return route_make(ND645_DISPATCH_OBJECT, (nd_dl645_action_t)0, 0u,
                          0u);
    }
    if (route_match(row->match, frame_addr, tsa, request) == 0) {
        return route_make(ND645_DISPATCH_SILENT, (nd_dl645_action_t)0, 0u,
                          0u);
    }
    return route_make((nd645_dispatch_t)row->dispatch,
                      (nd_dl645_action_t)row->action, row->rx_offset,
                      row->readback);
}
