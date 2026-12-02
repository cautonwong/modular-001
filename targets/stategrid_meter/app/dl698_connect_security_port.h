#ifndef ND_TARGET_STATEGRID_APP_DL698_CONNECT_SECURITY_PORT_H
#define ND_TARGET_STATEGRID_APP_DL698_CONNECT_SECURITY_PORT_H

#include "components/protocol/dl698/nd_dl698_connect_security_port.h"
#include "components/protocol/dl698/parameter_port.h"

/* Product binding for the CONNECT mechanism port: the meter instance for the
 * ESAM calls and the parameter block for the password compare. */
typedef struct nd_dl698_connect_ctx {
    void *instance;
    const nd_dl698_parameter_port_t *parameter;
} nd_dl698_connect_ctx_t;

const nd_dl698_connect_security_port_t *dl698_connect_security_port(void);

#endif
