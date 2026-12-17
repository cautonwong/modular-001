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
 * delta page write plus its verify read, with 2x margin. This does NOT bound
 * the full synchronous PowerOff_Save_data path: up to two 188 B snapshot
 * commits (12 + 172 + 4; 8 page writes), the 512 B persistent EEPROM block
 * (5 pages) and an optional 4 B write; see docs/design/timing-budget.md.
 * Values are board assumptions until HIL measures the actual rail. */
#define BOARD_HOLDUP_MS 20u
#define BOARD_EEPROM_PAGE_WRITE_MS 5u
#define BOARD_EEPROM_PAGE_BYTES 128u
_Static_assert(ND_BROWNOUT_MAX_WRITE_MS(BOARD_EEPROM_PAGE_WRITE_MS,
                                        BOARD_EEPROM_PAGE_BYTES)
                   <= BOARD_HOLDUP_MS / 2u,
               "brownout delta write must fit half the holdup window");

#endif
