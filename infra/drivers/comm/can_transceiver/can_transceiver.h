#ifndef ND_INFRA_DRIVERS_COMM_CAN_TRANSCEIVER_H
#define ND_INFRA_DRIVERS_COMM_CAN_TRANSCEIVER_H

#include <stdint.h>

#define ND_CAN_XCVR_STORAGE_BYTES 64u
#define ND_CAN_MODE_NORMAL 0u
#define ND_CAN_MODE_SILENT 1u
#define ND_CAN_MODE_STANDBY 2u
#define ND_CAN_STATUS_BUS_OFF 0x01u
#define ND_CAN_STATUS_TXD_TIMEOUT 0x02u

typedef struct {
    void *ctx;
    int (*set_mode)(void *ctx, uint8_t mode);
    int (*write_frame)(void *ctx, const uint8_t *frame, uint8_t dlc);
    int (*read_status)(void *ctx, uint8_t *status);
} nd_can_xcvr_bus_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_CAN_XCVR_STORAGE_BYTES];
} nd_can_xcvr_storage_t;

typedef struct nd_can_xcvr nd_can_xcvr_t;

nd_can_xcvr_t *nd_can_xcvr_init(nd_can_xcvr_storage_t *storage,
                                const nd_can_xcvr_bus_t *bus);
nd_can_xcvr_t *nd_can_xcvr_start(nd_can_xcvr_t *dev, uint8_t mode,
                                 const uint8_t *frame, uint8_t dlc);
int nd_can_xcvr_step(nd_can_xcvr_t *dev);
int nd_can_xcvr_clear_fault(nd_can_xcvr_t *dev);
int nd_can_xcvr_fault_latched(const nd_can_xcvr_t *dev);

#endif
