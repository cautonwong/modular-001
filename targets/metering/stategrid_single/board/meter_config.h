#ifndef ND_METER_CONFIG_H
#define ND_METER_CONFIG_H

/* Parameter ids inside the legacy parameter block. */
#define ND_METER_TYPE_PARAM_ID 1030
#define ND_ADJ_OTHER_PARAM_ID 1105
#define ND_ADJ_PGAIN0_PARAM_ID 1103
#define ND_HEAT_CMP_VALUE_PARAM_ID 1107

/* Board ADC channels. */
#define ND_ADC_CHANNEL_BATTERY 2
#define ND_ADC_CHANNEL_TEMPERATURE 10

#include "domains/common/brownout_delta.h"

/* Brownout-delta budget: the holdup rail must cover the worst-case 128-byte
 * delta page write plus its verify read, with 2x margin. The legacy full
 * mirror path writes at most 10 pages (4 snapshot + 5 persistent + 1 frozen
 * time) at 5 ms/page = 50 ms lower bound; its 70 ms budget is a board
 * assumption pending HIL hold-up capacitor measurement, not a verified
 * window. See docs/design/timing-budget.md. */
#define BOARD_HOLDUP_MS 20u
#define BOARD_EEPROM_PAGE_WRITE_MS 5u
#define BOARD_EEPROM_PAGE_BYTES 128u
#define STG_POWEROFF_MAX_PAGES 10u
#define STG_POWEROFF_MAX_WRITE_MS (STG_POWEROFF_MAX_PAGES * 5u)
#define STG_LEGACY_POWEROFF_HOLDUP_BUDGET_MS 70u
_Static_assert(ND_BROWNOUT_MAX_WRITE_MS(BOARD_EEPROM_PAGE_WRITE_MS,
                                        BOARD_EEPROM_PAGE_BYTES)
                   <= BOARD_HOLDUP_MS / 2u,
               "brownout delta write must fit half the holdup window");
_Static_assert(STG_POWEROFF_MAX_WRITE_MS
                   <= STG_LEGACY_POWEROFF_HOLDUP_BUDGET_MS,
               "legacy power-off save must fit its hold-up budget");

#endif
