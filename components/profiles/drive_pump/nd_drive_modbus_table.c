#include "components/profiles/drive_pump/nd_drive_modbus_table.h"

#include <stddef.h>

static const nd_drive_reg_entry_t nd_drive_regs[] = {
    {0x0000u, ND_DRIVE_KIND_TARGET_SPEED, ND_DRIVE_ACCESS_RW, 0u, 1000u, 1u},
    {0x0001u, ND_DRIVE_KIND_CURRENT_SPEED, ND_DRIVE_ACCESS_R, 0u, 65535u, 1u},
    {0x0002u, ND_DRIVE_KIND_BUS_MV, ND_DRIVE_ACCESS_R, 0u, 65535u, 1u},
    {0x0003u, ND_DRIVE_KIND_CURRENT_MA, ND_DRIVE_ACCESS_R, 0u, 65535u, 1u},
    {0x0004u, ND_DRIVE_KIND_TEMP_C, ND_DRIVE_ACCESS_R, 0u, 65535u, 1u},
    {0x0005u, ND_DRIVE_KIND_DUTY_U, ND_DRIVE_ACCESS_R, 0u, 1000u, 1u},
    {0x0006u, ND_DRIVE_KIND_DUTY_V, ND_DRIVE_ACCESS_R, 0u, 1000u, 1u},
    {0x0007u, ND_DRIVE_KIND_DUTY_W, ND_DRIVE_ACCESS_R, 0u, 1000u, 1u},
    {0x0008u, ND_DRIVE_KIND_FAULT_CODE, ND_DRIVE_ACCESS_R, 0u, 65535u, 1u},
    {0x0009u, ND_DRIVE_KIND_ENABLE, ND_DRIVE_ACCESS_RW, 0u, 1u, 1u},
    {0x000Au, ND_DRIVE_KIND_CLEAR_FAULT, ND_DRIVE_ACCESS_W, 0u, 1u, 1u},
};

static const nd_drive_reg_entry_t *find_reg(uint16_t reg_addr)
{
    for (size_t index = 0u;
         index < sizeof(nd_drive_regs) / sizeof(nd_drive_regs[0]);
         index++) {
        if (nd_drive_regs[index].reg_addr == reg_addr) {
            return &nd_drive_regs[index];
        }
    }
    return NULL;
}

static uint16_t clamp_u16(int32_t value)
{
    if (value < 0) {
        return 0u;
    }
    if (value > 65535) {
        return 65535u;
    }
    return (uint16_t)value;
}

int nd_drive_modbus_read(const nd_bldc_foc_t *foc, uint16_t reg_addr,
                         uint16_t *value)
{
    const nd_drive_reg_entry_t *entry = find_reg(reg_addr);
    nd_bldc_foc_status_t status;
    if (foc == NULL || value == NULL || entry == NULL
        || (entry->access & ND_DRIVE_ACCESS_R) == 0u
        || nd_bldc_foc_status(foc, &status) != 0) {
        return -1;
    }
    switch (entry->kind) {
    case ND_DRIVE_KIND_TARGET_SPEED:
        *value = status.target_duty;
        break;
    case ND_DRIVE_KIND_CURRENT_SPEED:
        *value = status.speed_rpm;
        break;
    case ND_DRIVE_KIND_BUS_MV:
        *value = clamp_u16(status.bus_mv);
        break;
    case ND_DRIVE_KIND_CURRENT_MA:
        *value = clamp_u16(status.current_ma);
        break;
    case ND_DRIVE_KIND_TEMP_C:
        *value = clamp_u16((int32_t)status.temp_c);
        break;
    case ND_DRIVE_KIND_DUTY_U:
        *value = status.duty_u;
        break;
    case ND_DRIVE_KIND_DUTY_V:
        *value = status.duty_v;
        break;
    case ND_DRIVE_KIND_DUTY_W:
        *value = status.duty_w;
        break;
    case ND_DRIVE_KIND_FAULT_CODE:
        *value = (uint16_t)status.fault_mask;
        break;
    case ND_DRIVE_KIND_ENABLE:
        *value = status.enabled;
        break;
    default:
        return -1;
    }
    return 0;
}

int nd_drive_modbus_write(nd_bldc_foc_t *foc, uint16_t reg_addr,
                          uint16_t value,
                          const nd_bldc_foc_input_t *current_input)
{
    const nd_drive_reg_entry_t *entry = find_reg(reg_addr);
    if (foc == NULL || entry == NULL
        || (entry->access & ND_DRIVE_ACCESS_W) == 0u
        || value < entry->min_val || value > entry->max_val) {
        return -1;
    }
    switch (entry->kind) {
    case ND_DRIVE_KIND_TARGET_SPEED:
        return nd_bldc_foc_set_target_duty(foc, value);
    case ND_DRIVE_KIND_ENABLE:
        return nd_bldc_foc_set_enable(foc, (uint8_t)value);
    case ND_DRIVE_KIND_CLEAR_FAULT:
        if (value == 0u) {
            return 0;
        }
        return nd_bldc_foc_clear_fault(foc, current_input);
    default:
        return -1;
    }
}

uint16_t nd_drive_modbus_table_count(void)
{
    return (uint16_t)(sizeof(nd_drive_regs) / sizeof(nd_drive_regs[0]));
}
