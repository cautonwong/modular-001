#ifndef ND_APPLICATION_ADAPTERS_DL698_PARAMETER_PORT_H
#define ND_APPLICATION_ADAPTERS_DL698_PARAMETER_PORT_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    DL698_PARAM_SECURITY_MODE_EXDATA = 0,
    DL698_PARAM_SECURITY_MODE_EN,
    DL698_PARAM_COUNT
} dl698_parameter_t;

typedef struct nd_dl698_parameter_port {
    void *ctx;
    int (*read)(void *ctx, dl698_parameter_t parameter, uint8_t *buffer,
                size_t length);
} nd_dl698_parameter_port_t;

void dl698_bind_parameters(const nd_dl698_parameter_port_t *port);

int dl698_parameter_read(dl698_parameter_t parameter, uint8_t *buffer,
                         size_t length);

#endif
