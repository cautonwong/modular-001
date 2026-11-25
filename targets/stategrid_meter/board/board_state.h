#ifndef ND_TARGET_STATEGRID_BOARD_STATE_H
#define ND_TARGET_STATEGRID_BOARD_STATE_H

#include <stdint.h>

#include "infra/drivers/storage/eeprom/eeprom.h"
#include "infra/drivers/security/esam/esam.h"
#include "infra/drivers/storage/mx25l3206e/mx25l3206e.h"

typedef struct stategrid_board_state {
    nd_eeprom_storage_t eeprom_storage;
    nd_eeprom_t *eeprom;
    uint8_t DEVICE_ERR;
    uint8_t error_streak;
    nd_mx25l3206e_storage_t flash_storage;
    nd_mx25l3206e_t *flash;
    nd_esam_storage_t esam_storage;
    nd_esam_t *esam;
} stategrid_board_state_t;

void stategrid_board_init(stategrid_board_state_t *state);
stategrid_board_state_t *stategrid_board_root(void);
stategrid_board_state_t *stategrid_context_board(void *instance);

#endif
