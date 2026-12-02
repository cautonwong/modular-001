#ifndef ND_PROTOCOL_DL698_REPORT_LIST_H
#define ND_PROTOCOL_DL698_REPORT_LIST_H

#include <stddef.h>
#include <stdint.h>

#include "components/protocol/dl698/nd_dl698_report_port.h"

/* 3320 report list wire codec. The decoded list type is the port's value
 * object; the state edits live in the target implementation. */
#define ND_REPORT_LIST_MAX ND_DL698_REPORT_LIST_MAX

typedef nd_dl698_report_list_t nd_report_list_t;

int nd_report_list_parse(nd_report_list_t *list, const uint8_t *buffer,
                         size_t length);
size_t nd_report_list_encode(const nd_report_list_t *list, uint8_t *buffer,
                             size_t length);

#endif
