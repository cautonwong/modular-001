#include "infra/drivers/comm/can_transceiver/can_transceiver.h"

#include <stddef.h>

enum {
    CAN_IDLE = 0,
    CAN_SET_MODE,
    CAN_WRITE_FRAME,
    CAN_READ_STATUS,
    CAN_DONE,
    CAN_FAILED
};

struct nd_can_xcvr {
    nd_can_xcvr_bus_t bus;
    uint8_t frame[8];
    uint8_t dlc;
    uint8_t mode;
    uint8_t state;
    uint8_t fault_latched;
};

_Static_assert(sizeof(struct nd_can_xcvr) <= sizeof(nd_can_xcvr_storage_t),
               "can transceiver storage too small");
_Static_assert(_Alignof(struct nd_can_xcvr) <= _Alignof(nd_can_xcvr_storage_t),
               "can transceiver storage under-aligned");

nd_can_xcvr_t *nd_can_xcvr_init(nd_can_xcvr_storage_t *storage,
                                const nd_can_xcvr_bus_t *bus)
{
    struct nd_can_xcvr *dev;
    if (storage == NULL || bus == NULL || bus->set_mode == NULL
        || bus->write_frame == NULL || bus->read_status == NULL) {
        return NULL;
    }
    dev = (struct nd_can_xcvr *)storage;
    dev->bus = *bus;
    dev->dlc = 0u;
    dev->mode = ND_CAN_MODE_NORMAL;
    dev->state = CAN_IDLE;
    dev->fault_latched = 0u;
    for (uint32_t index = 0u; index < 8u; index++) {
        dev->frame[index] = 0u;
    }
    return dev;
}

nd_can_xcvr_t *nd_can_xcvr_start(nd_can_xcvr_t *dev, uint8_t mode,
                                 const uint8_t *frame, uint8_t dlc)
{
    if (dev == NULL || dev->fault_latched != 0u
        || mode > ND_CAN_MODE_STANDBY || dlc > 8u
        || (dlc > 0u && frame == NULL)) {
        return NULL;
    }
    if (dev->state != CAN_IDLE && dev->state != CAN_DONE
        && dev->state != CAN_FAILED) {
        return NULL;
    }
    dev->mode = mode;
    dev->dlc = dlc;
    for (uint32_t index = 0u; index < 8u; index++) {
        dev->frame[index] = index < dlc ? frame[index] : 0u;
    }
    dev->state = CAN_SET_MODE;
    return dev;
}

int nd_can_xcvr_step(nd_can_xcvr_t *dev)
{
    uint8_t status;
    if (dev == NULL) {
        return -1;
    }
    switch (dev->state) {
    case CAN_SET_MODE:
        if (dev->bus.set_mode(dev->bus.ctx, dev->mode) != 0) {
            dev->state = CAN_FAILED;
            return -1;
        }
        dev->state = dev->dlc > 0u ? CAN_WRITE_FRAME : CAN_DONE;
        return dev->state == CAN_DONE ? 1 : 0;
    case CAN_WRITE_FRAME:
        if (dev->bus.write_frame(dev->bus.ctx, dev->frame, dev->dlc) != 0) {
            dev->state = CAN_FAILED;
            return -1;
        }
        dev->state = CAN_READ_STATUS;
        return 0;
    case CAN_READ_STATUS:
        status = 0u;
        if (dev->bus.read_status(dev->bus.ctx, &status) != 0) {
            dev->state = CAN_FAILED;
            return -1;
        }
        if ((status & (ND_CAN_STATUS_BUS_OFF | ND_CAN_STATUS_TXD_TIMEOUT)) != 0u) {
            dev->fault_latched = 1u;
            dev->state = CAN_FAILED;
            return -1;
        }
        dev->state = CAN_DONE;
        return 1;
    case CAN_DONE:
        return 1;
    case CAN_FAILED:
        return -1;
    case CAN_IDLE:
    default:
        return 0;
    }
}

int nd_can_xcvr_clear_fault(nd_can_xcvr_t *dev)
{
    if (dev == NULL) {
        return -1;
    }
    dev->fault_latched = 0u;
    dev->state = CAN_IDLE;
    return 0;
}

int nd_can_xcvr_fault_latched(const nd_can_xcvr_t *dev)
{
    return dev != NULL && dev->fault_latched != 0u ? 1 : 0;
}
