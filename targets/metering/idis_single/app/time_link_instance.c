#include "targets/metering/idis_single/board/time_link_instance.h"

/* The hardware timer instance is board state. Keep it in a non-LTO object so
 * the linker map attributes the .bss bytes to this source, not an ltrans
 * partition. */
struct ndv_time_link ndv_time_link_instance;
