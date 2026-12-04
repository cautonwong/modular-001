#ifndef ND_APPLICATION_ADAPTERS_DL698_PARAMETER_PORT_H
#define ND_APPLICATION_ADAPTERS_DL698_PARAMETER_PORT_H

#include <stddef.h>
#include <stdint.h>

/* Explicit security-mode table: one count byte, then 4-byte {OI, mode}
 * entries. The length is part of the parameter-block layout. */
#define SecurityMode_EXData_LEN 101

typedef enum {
    DL698_PARAM_SECURITY_MODE_EXDATA = 0,
    DL698_PARAM_SECURITY_MODE_EN,
    DL698_PARAM_REPORT_FOLLOW_EN,
    DL698_PARAM_REPORT_CHANNEL,
    DL698_PARAM_REPORT_ACTIVE_EN,
    DL698_PARAM_REPORT_3320_LIST_IR,
    DL698_PARAM_REPORT_3320_LIST_RS485_1,
    DL698_PARAM_REPORT_3320_LIST_PLC,
    DL698_PARAM_REPORT_3320_LIST_RS485_2,
    DL698_PARAM_CONNECT_PASSWORD,
    DL698_PARAM_COUNT
} dl698_parameter_t;

/* Cardinality 1: one parameter store per stategrid image, linked directly.
 * ctx is the product context. */
int dl698_parameter_read(void *ctx, dl698_parameter_t parameter,
                         uint8_t *buffer, size_t length);

int dl698_parameter_write(void *ctx, dl698_parameter_t parameter,
                          const uint8_t *buffer, size_t length);

#endif
