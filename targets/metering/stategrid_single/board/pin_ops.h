#ifndef ND_BOARD_PIN_OPS_H
#define ND_BOARD_PIN_OPS_H

#include <stdint.h>

#ifndef BIT
#define BIT(x) (1ul << (x))
#endif

uint32_t nd_pin_bitband_addr(uint32_t addr, uint32_t bit);
void nd_pin_reg_set(uint32_t addr, uint32_t mask);
void nd_pin_reg_clear(uint32_t addr, uint32_t mask);
void nd_pin_write(uint32_t addr, uint32_t bit, int high);
int nd_pin_read(uint32_t addr, uint32_t bit);

#endif
