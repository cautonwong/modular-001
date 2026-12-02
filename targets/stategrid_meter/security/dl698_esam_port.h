#ifndef ND_TARGET_STATEGRID_SECURITY_DL698_ESAM_PORT_H
#define ND_TARGET_STATEGRID_SECURITY_DL698_ESAM_PORT_H

#include "components/protocol/dl698/nd_dl698_esam_port.h"

/* Product binding for the 698 ESAM port: the composition root binds the
 * meter instance, the port runs the chip calls. */
typedef struct nd_dl698_esam_ctx {
    void *instance;
} nd_dl698_esam_ctx_t;

const nd_dl698_esam_port_t *dl698_esam_port(void);

#endif
