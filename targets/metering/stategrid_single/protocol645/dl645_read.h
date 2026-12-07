#ifndef ND_TARGET_STATEGRID_DL645_READ_H
#define ND_TARGET_STATEGRID_DL645_READ_H

#include <stdint.h>

struct context_645_t;

/* 0x11 DI read entry. Validates the link, answers a calibration request,
 * echoes the four DI bytes, and dispatches the DI class onto the generated
 * catalog and the shared 698 object model. Returns 0 with *len set, 1 for an
 * error response, or -1 for silence. */
int8_t dl645_read_di(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                     uint8_t *len, struct context_645_t *ctx);

#endif /* ND_TARGET_STATEGRID_DL645_READ_H */
