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
    uint8_t i = ND645_ADDR_LEN;

    while ((wildcard != 0u) && (i > 0u) && (addr[i - 1u] == 0xAAu)) {
        i--;
        addr[i] = tsa[i];
    }
    return (uint8_t)(memcmp(addr, tsa, ND645_ADDR_LEN) != 0);
}

uint8_t nd645_request_classify(const uint8_t addr[ND645_ADDR_LEN],
                               const uint8_t tsa[ND645_ADDR_LEN])
{
    uint8_t copy[ND645_ADDR_LEN];

    memcpy(copy, addr, sizeof(copy));
    if (nd645_addr_match(copy, tsa, 0) == 0u) {
        return SA_TYPE_SINGLE645;
    }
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
    uint8_t action_match; /* action bits 0..4, match bits 5..7 */
    uint8_t flags; /* bits 0..3 rx_offset, bit 4 readback, bits 5..6 dispatch */
} nd645_route_desc_t;

#define ND645_ROUTE_ACTION_MATCH(action, match) \
    ((uint8_t)(((action) & 0x1Fu) | ((match) << 5)))
#define ND645_ROUTE_FLAGS(offset, dispatch, readback) \
    ((uint8_t)(((offset) & 0x0Fu) | ((readback) ? 0x10u : 0u) \
               | (((dispatch) & 3u) << 5)))

/* The legacy control-byte dispatch table, one row per accepted control. */
static const nd645_route_desc_t k_routes[] = {
    { 0x01, ND645_ROUTE_ACTION_MATCH(ND_DL645_UPGRADE_IMAGE_READ, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
    { 0x04, ND645_ROUTE_ACTION_MATCH(ND_DL645_UPGRADE_IMAGE_WRITE, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
    { 0x03, ND645_ROUTE_ACTION_MATCH(ND_DL645_SECURITY_AUTHENTICATE, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
    { 0x08, ND645_ROUTE_ACTION_MATCH(ND_DL645_OTHER_TIME_ADJUST, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 0) },
    { 0x11, ND645_ROUTE_ACTION_MATCH(ND_DL645_READ_DI, ND645_MATCH_WILD), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
    { 0x12, ND645_ROUTE_ACTION_MATCH(0, ND645_MATCH_EXACT), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_FOLLOW, 0) },
    { 0x13, ND645_ROUTE_ACTION_MATCH(0, ND645_MATCH_BROADCAST), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_ADDRESS, 0) },
    { 0x14, ND645_ROUTE_ACTION_MATCH(ND_DL645_WRITE_DI, ND645_MATCH_WRITE_DI), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
    { 0x15, ND645_ROUTE_ACTION_MATCH(ND_DL645_OTHER_WRITE_ADDRESS, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 0) },
    { 0x16, ND645_ROUTE_ACTION_MATCH(ND_DL645_FREEZE_RECORD, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 0) },
    { 0x17, ND645_ROUTE_ACTION_MATCH(ND_DL645_OTHER_SET_BAUD, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 0) },
    { 0x1A, ND645_ROUTE_ACTION_MATCH(ND_DL645_CLEAR_METER, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 1) },
    { 0x1B, ND645_ROUTE_ACTION_MATCH(ND_DL645_CLEAR_EVENTS, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 1) },
    { 0x1C, ND645_ROUTE_ACTION_MATCH(ND_DL645_CONTROL_REMOTE, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 1) },
    { 0x1D, ND645_ROUTE_ACTION_MATCH(ND_DL645_CONTROL_MULTIPORT, ND645_MATCH_ANY), ND645_ROUTE_FLAGS(0, ND645_DISPATCH_OBJECT, 0) },
    { 0x1F, ND645_ROUTE_ACTION_MATCH(ND_DL645_OTHER_VENDOR, ND645_MATCH_EXACT), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
    { ND645_LONG_CTRL, ND645_ROUTE_ACTION_MATCH(ND_DL645_UPGRADE_FILE, ND645_MATCH_EXACT), ND645_ROUTE_FLAGS(11, ND645_DISPATCH_OBJECT, 1) },
    { 0x60, ND645_ROUTE_ACTION_MATCH(ND_DL645_READ_CALIBRATION, ND645_MATCH_WILD), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
    { 0x61, ND645_ROUTE_ACTION_MATCH(ND_DL645_WRITE_CALIBRATION, ND645_MATCH_WILD), ND645_ROUTE_FLAGS(10, ND645_DISPATCH_OBJECT, 1) },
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
    if (match == ND645_MATCH_ANY) {
        return 1;
    }
    if (match == ND645_MATCH_EXACT) {
        return nd645_addr_match(addr, tsa, 0) == 0u;
    }
    if (match == ND645_MATCH_WILD) {
        return nd645_addr_match(addr, tsa, 1) == 0u;
    }
    if (match == ND645_MATCH_BROADCAST) {
        return (nd645_addr_all(addr, 0xAAu) == 0u)
               && (request->data_len == 0u);
    }
    return (nd645_addr_match(addr, tsa, 0) == 0u)
           || ((nd645_addr_match(addr, tsa, 1) == 0u)
               && (request->id == 0xA8000100u));
}

nd645_route_t nd645_request_route(const nd645_request_t *request,
                                  uint8_t frame_addr[ND645_ADDR_LEN],
                                  const uint8_t tsa[ND645_ADDR_LEN])
{
    const nd645_route_desc_t *row;
    const nd645_route_desc_t *end =
        k_routes + sizeof(k_routes) / sizeof(k_routes[0]);

    for (row = k_routes; row < end; row++) {
        if (row->ctrl == request->ctrl) {
            break;
        }
    }
    if (row == end) {
        /* The legacy default still reaches the object port with action 0. */
        return route_make(ND645_DISPATCH_OBJECT, (nd_dl645_action_t)0, 0u,
                          0u);
    }
    if (route_match((uint8_t)(row->action_match >> 5), frame_addr, tsa,
                    request) == 0) {
        return route_make(ND645_DISPATCH_SILENT, (nd_dl645_action_t)0, 0u,
                          0u);
    }
    return route_make((nd645_dispatch_t)((row->flags >> 5) & 3u),
                      (nd_dl645_action_t)(row->action_match & 0x1Fu),
                      (uint16_t)(row->flags & 0x0Fu),
                      (uint8_t)((row->flags >> 4) & 1u));
}
