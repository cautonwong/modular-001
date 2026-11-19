#ifndef ND_INFRA_BOARD_STATEGRID_SINGLE_PHASE_BOARD_EEPROM_H
#define ND_INFRA_BOARD_STATEGRID_SINGLE_PHASE_BOARD_EEPROM_H

#include <stdint.h>

#include "infra/drivers/storage/eeprom/eeprom.h"

/* Bit 1 reports a transient EEPROM bus fault. Bit 2 latches a damaged
 * persistent record that boot refuses to overwrite. */
#define BOARD_EEPROM_FAULT_RECORD (1u << 2)
extern uint8_t DEVICE_ERR;

#define BOARD_EEPROM_SIZE 0xFFFFu

nd_eeprom_t *board_eeprom(void);

#endif
