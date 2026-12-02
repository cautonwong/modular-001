#ifndef ND_TARGET_STATEGRID_DL698_REPORT_PORT_H
#define ND_TARGET_STATEGRID_DL698_REPORT_PORT_H

#include "components/core/ports/platform.h"
#include "components/core/ports/resource_access.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"

/* The product's report binding. The composition root fills one per link with
 * the product instance, the core ports the policy reads and the product's
 * report state pointers, then binds the static const table with it into the
 * link context. */
typedef struct nd_dl698_report_ctx {
    void *instance;
    const nd_platform_port_t *platform;
    const nd_resource_port_t *resource;
    uint8_t *rtc_cnt;
    uint32_t *ac_power_off_sec_cnt;
    uint8_t *reset_flag;
    uint16_t *report_flag;
    /* Set by an ACK confirmation, consumed by the next EVENT_OUT so the
     * report PIID advances once per ACK (legacy need_report_piid). */
    uint8_t piid_pending;
} nd_dl698_report_ctx_t;

struct stategrid_context_t;

void report_port_open(struct stategrid_context_t *instance);

/* Clear the active-report retry counters for one report type (the retry index
 * values from report_retry.h). */
void dl698_report_retry_clear(void *instance, uint8_t type);

const nd_dl698_report_port_t *dl698_report_port(void);

#endif /* ND_TARGET_STATEGRID_DL698_REPORT_PORT_H */
