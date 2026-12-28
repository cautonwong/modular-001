#ifndef ND_PROFILES_DRIVE_PUMP_MODBUS_TABLE_H
#define ND_PROFILES_DRIVE_PUMP_MODBUS_TABLE_H

#include <stdint.h>

#include "domains/drive/bldc_foc.h"

/* Compact 10-byte static const Modbus register row; no callbacks. */
typedef struct {
    uint16_t reg_addr;
    uint8_t kind;
    uint8_t access;
    uint16_t min_val;
    uint16_t max_val;
    uint16_t scale;
} nd_drive_reg_entry_t;

_Static_assert(sizeof(nd_drive_reg_entry_t) == 10u,
               "drive modbus table entry must stay 10 bytes");

enum {
    ND_DRIVE_KIND_TARGET_SPEED = 0u,
    ND_DRIVE_KIND_CURRENT_SPEED,
    ND_DRIVE_KIND_BUS_MV,
    ND_DRIVE_KIND_CURRENT_MA,
    ND_DRIVE_KIND_TEMP_C,
    ND_DRIVE_KIND_DUTY_U,
    ND_DRIVE_KIND_DUTY_V,
    ND_DRIVE_KIND_DUTY_W,
    ND_DRIVE_KIND_FAULT_CODE,
    ND_DRIVE_KIND_ENABLE,
    ND_DRIVE_KIND_CLEAR_FAULT
};

#define ND_DRIVE_REG_CLEAR_FAULT 0x000Au
#define ND_DRIVE_ACCESS_R 1u
#define ND_DRIVE_ACCESS_W 2u
#define ND_DRIVE_ACCESS_RW (ND_DRIVE_ACCESS_R | ND_DRIVE_ACCESS_W)

int nd_drive_modbus_read(const nd_bldc_foc_t *foc, uint16_t reg_addr,
                         uint16_t *value);
int nd_drive_modbus_write(nd_bldc_foc_t *foc, uint16_t reg_addr,
                          uint16_t value,
                          const nd_bldc_foc_input_t *current_input);
uint16_t nd_drive_modbus_table_count(void);

#endif
