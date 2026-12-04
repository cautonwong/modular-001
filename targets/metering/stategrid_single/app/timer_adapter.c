#include "targets/metering/stategrid_single/board/time_link_instance.h"
struct ndv_time_link ndv_time_link_instance;
#include "domains/common/timer.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include <stddef.h>
#include "targets/metering/stategrid_single/app/stategrid_context.h"

void nd_timer_start_one(void *ctx, uint8_t timer_id, uint32_t count)
{
    (void)ctx;
    ndv_timer_start_one(&ndv_time_link_instance, timer_id, count);
}
