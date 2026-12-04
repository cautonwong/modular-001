#ifndef ND_TARGET_STATEGRID_DISPLAY_DATA_PORT_H
#define ND_TARGET_STATEGRID_DISPLAY_DATA_PORT_H

#include <stdint.h>

/* The display defines the data it needs and the composition root answers it.
 * The semantic keys are the display direction and identity item; the wire OAD
 * they correspond to stays in the port implementation. */

typedef enum {
    ND_DISPLAY_ENERGY_COMBINED = 0,
    ND_DISPLAY_ENERGY_FORWARD = 1,
    ND_DISPLAY_ENERGY_REVERSE = 2
} nd_display_energy_dir_t;

typedef enum {
    ND_DISPLAY_ID_NONE = 0,
    ND_DISPLAY_ID_METER_ADDRESS = 1,
    ND_DISPLAY_ID_METER_NUMBER = 2,
    ND_DISPLAY_ID_CUSTOMER_NUMBER = 3,
    ND_DISPLAY_ID_METER_CONSTANT = 4
} nd_display_identity_t;

/* Current active energy: 9 encoded bytes (A-XDR tag then 8 BCD bytes). */
typedef int (*nd_display_energy_fn)(void *ctx, nd_display_energy_dir_t direction,
                                    uint8_t tariff, uint8_t *out);

/* Settlement active energy for a month offset: up to capacity bytes, the
 * same encoding the record read returns (10 bytes on success). */
typedef int (*nd_display_settlement_fn)(void *ctx,
                                        nd_display_energy_dir_t direction,
                                        uint8_t tariff, uint8_t months_ago,
                                        uint8_t *out, uint16_t capacity);

/* Identity item: up to 10 encoded bytes. */
typedef int (*nd_display_identity_fn)(void *ctx, nd_display_identity_t item,
                                      uint8_t *out);

/* Target-local data-view port. Possible implementations:
 * targets/metering/stategrid_single/app/display_data_adapter.c and the host fake in
 * tests/unit/test_display_data_port.c. -fstack-usage: callees are those two. */
typedef struct nd_display_data_port {
    nd_display_energy_fn energy;
    nd_display_settlement_fn settlement;
    nd_display_identity_fn identity;
} nd_display_data_port_t;

/* Composition-root implementation; the table is static const. */
const nd_display_data_port_t *nd_display_data_port(void);

#endif /* ND_TARGET_STATEGRID_DISPLAY_DATA_PORT_H */
