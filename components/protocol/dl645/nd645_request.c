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
    request->ctrl = buf[8];
    memcpy(request->addr, buf + 1, ND645_ADDR_LEN);
    if (request->ctrl == ND645_LONG_CTRL) {
        data = (uint8_t *)(buf + 11);
        data_len = (uint16_t)((uint16_t)buf[9] | ((uint16_t)buf[10] << 8));
    } else {
        data = (uint8_t *)(buf + 10);
        data_len = buf[9];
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
    request->id = (uint32_t)scrambled[0] | ((uint32_t)scrambled[1] << 8)
                  | ((uint32_t)scrambled[2] << 16)
                  | ((uint32_t)scrambled[3] << 24);
    request->sa = SA_TYPE_NONE645;
}

static nd645_route_t route_object(nd_dl645_action_t action, uint16_t offset,
                                  uint8_t readback)
{
    nd645_route_t route;

    route.dispatch = ND645_DISPATCH_OBJECT;
    route.action = action;
    route.rx_offset = offset;
    route.readback = readback;
    return route;
}

static nd645_route_t route_silent(void)
{
    nd645_route_t route;

    route.dispatch = ND645_DISPATCH_SILENT;
    route.action = (nd_dl645_action_t)0;
    route.rx_offset = 0;
    route.readback = 0;
    return route;
}

static nd645_route_t route_dispatch(nd645_dispatch_t dispatch)
{
    nd645_route_t route = route_silent();

    route.dispatch = dispatch;
    return route;
}

nd645_route_t nd645_request_route(const nd645_request_t *request,
                                  uint8_t frame_addr[ND645_ADDR_LEN],
                                  const uint8_t tsa[ND645_ADDR_LEN])
{
    switch (request->ctrl) {
    case 0x01:
        return route_object(ND_DL645_UPGRADE_IMAGE_READ, 10u, 1u);
    case 0x04:
        return route_object(ND_DL645_UPGRADE_IMAGE_WRITE, 10u, 1u);
    case 0x03:
        return route_object(ND_DL645_SECURITY_AUTHENTICATE, 10u, 1u);
    case 0x08:
        return route_object(ND_DL645_OTHER_TIME_ADJUST, 0u, 0u);
    case 0x11:
        if (nd645_addr_match(frame_addr, tsa, 1) == 0u) {
            return route_object(ND_DL645_READ_DI, 10u, 1u);
        }
        return route_silent();
    case 0x12:
        if (nd645_addr_match(frame_addr, tsa, 0) == 0u) {
            return route_dispatch(ND645_DISPATCH_FOLLOW);
        }
        return route_silent();
    case 0x13:
        if ((nd645_addr_all(frame_addr, 0xAAu) == 0u)
            && (request->data_len == 0u)) {
            return route_dispatch(ND645_DISPATCH_ADDRESS);
        }
        return route_silent();
    case 0x14:
        if (nd645_addr_match(frame_addr, tsa, 0) == 0u) {
            return route_object(ND_DL645_WRITE_DI, 10u, 1u);
        }
        if ((nd645_addr_match(frame_addr, tsa, 1) == 0u)
            && (request->id == 0xA8000100u)) {
            return route_object(ND_DL645_WRITE_DI, 10u, 1u);
        }
        return route_silent();
    case 0x15:
        return route_object(ND_DL645_OTHER_WRITE_ADDRESS, 0u, 0u);
    case 0x16:
        return route_object(ND_DL645_FREEZE_RECORD, 0u, 0u);
    case 0x17:
        return route_object(ND_DL645_OTHER_SET_BAUD, 0u, 0u);
    case 0x1A:
        return route_object(ND_DL645_CLEAR_METER, 0u, 1u);
    case 0x1B:
        return route_object(ND_DL645_CLEAR_EVENTS, 0u, 1u);
    case 0x1C:
        return route_object(ND_DL645_CONTROL_REMOTE, 0u, 1u);
    case 0x1D:
        return route_object(ND_DL645_CONTROL_MULTIPORT, 0u, 0u);
    case 0x1F:
        if (nd645_addr_match(frame_addr, tsa, 0) == 0u) {
            return route_object(ND_DL645_OTHER_VENDOR, 10u, 1u);
        }
        return route_silent();
    case ND645_LONG_CTRL:
        if (nd645_addr_match(frame_addr, tsa, 0) == 0u) {
            return route_object(ND_DL645_UPGRADE_FILE, 11u, 1u);
        }
        return route_silent();
    case 0x60:
        if (nd645_addr_match(frame_addr, tsa, 1) == 0u) {
            return route_object(ND_DL645_READ_CALIBRATION, 10u, 1u);
        }
        return route_silent();
    case 0x61:
        if (nd645_addr_match(frame_addr, tsa, 1) == 0u) {
            return route_object(ND_DL645_WRITE_CALIBRATION, 10u, 1u);
        }
        return route_silent();
    default:
        return route_object((nd_dl645_action_t)0, 0u, 0u);
    }
}
