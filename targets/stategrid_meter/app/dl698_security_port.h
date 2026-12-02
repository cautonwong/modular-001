#ifndef ND_TARGET_STATEGRID_DL698_SECURITY_PORT_H
#define ND_TARGET_STATEGRID_DL698_SECURITY_PORT_H

#include "components/protocol/dl698/nd_dl698_security_port.h"
#include "components/protocol/dl698/parameter_port.h"

/* Product binding for the 698 security policy port: the meter instance for
 * meter-base state and the parameter block holding the mode tables. */
typedef struct nd_dl698_security_ctx {
    void *instance;
    const nd_dl698_parameter_port_t *parameter;
} nd_dl698_security_ctx_t;

const nd_dl698_security_port_t *dl698_security_port(void);

#endif
