#ifndef ND_TARGET_STATEGRID_REPORT_LIST_STATE_H
#define ND_TARGET_STATEGRID_REPORT_LIST_STATE_H

#include <stdint.h>

#include "components/protocol/dl698/nd_dl698_report_port.h"

/* Decoded 3320 report list edits. The parameter wire codec stays in the
 * protocol; these operate on a caller-owned decoded list. */
int nd_report_list_find(const nd_dl698_report_list_t *list, uint32_t oad);
int nd_report_list_remove_at(nd_dl698_report_list_t *list, uint8_t index);
int nd_report_list_remove(nd_dl698_report_list_t *list, uint32_t oad);
void nd_report_list_insert_front(nd_dl698_report_list_t *list, uint32_t oad);

#endif /* ND_TARGET_STATEGRID_REPORT_LIST_STATE_H */
