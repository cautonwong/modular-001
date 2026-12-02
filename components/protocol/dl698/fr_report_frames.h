#ifndef ND_PROTOCOL_DL698_FR_REPORT_FRAMES_H
#define ND_PROTOCOL_DL698_FR_REPORT_FRAMES_H

#include "fr_698.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"

/* Report APDU layout builders. The product port supplies the decoded record
 * and policy values; the builders only lay out the wire bytes. */
int nd_report_build_3011(void *instance, struct context_698_t *ctx,
                         uint8_t event_type,
                         const nd_dl698_report_source_t *src);
int nd_report_build_normal(void *instance, struct context_698_t *ctx,
                           const nd_dl698_report_source_t *src);

/* Target-facing report policy entry point, dispatched through the port. */
void EventOut_698_check(void *instance, struct context_698_t *ctx);
void report_2015state_judge(void *instance, struct context_698_t *ctx);

#endif
