#ifndef ND_TARGET_STATEGRID_BOARD_STATE_H
#define ND_TARGET_STATEGRID_BOARD_STATE_H

#include <stdint.h>

#include "infra/drivers/storage/eeprom/eeprom.h"

typedef struct stategrid_board_state {
    nd_eeprom_storage_t eeprom_storage;
    nd_eeprom_t *eeprom;
    uint8_t DEVICE_ERR;
    uint8_t error_streak;
} stategrid_board_state_t;

void stategrid_board_init(stategrid_board_state_t *state);
stategrid_board_state_t *stategrid_board_root(void);

#endif
