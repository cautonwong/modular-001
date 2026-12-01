#ifndef ND_TARGET_STATEGRID_METER_APP_DL698_RECORD_PORT_H
#define ND_TARGET_STATEGRID_METER_APP_DL698_RECORD_PORT_H

#include "components/protocol/dl698/nd_dl698_record_port.h"

struct context_698_t;

/* The product's 698 record port. The channel initializer binds the returned
 * table and the link context into each context_698_t. */
const nd_dl698_record_port_t *dl698_record_port(void);

/* Package one record for the target display/freeze adapters. */
int read_record_data_form_698_protocol(void *instance, uint8_t *buf,
                                       uint32_t Record_oad, uint32_t capture_oad,
                                       uint8_t last_no, uint16_t bufsize,
                                       struct context_698_t *ctx);

#endif /* ND_TARGET_STATEGRID_METER_APP_DL698_RECORD_PORT_H */
